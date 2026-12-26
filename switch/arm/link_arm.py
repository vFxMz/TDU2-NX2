"""Link the whole game for the console: rename the module's symbols, drop unused FFmpeg NEON
objects, link, and report what is missing."""
import collections, glob, os, re, subprocess

D = 'C:/devkitPro/devkitA64/bin/aarch64-none-elf-'
os.chdir(os.path.dirname(os.path.abspath(__file__)))
os.environ['DEVKITPRO'] = 'C:/devkitPro'
os.environ['TMP'] = os.environ['TEMP'] = os.path.abspath('tmp')


def rsp(name, items):
    open(name, 'w').write('\n'.join(items))
    return '@' + name


def nm(objs, flag):
    out = subprocess.run([D + 'nm.exe', '-g', flag, '-A', rsp('nm.rsp', objs)], capture_output=True, text=True).stdout
    found = collections.defaultdict(set)
    for line in out.splitlines():
        f, _, rest = line.partition(':')
        found[f].add(rest.split()[-1])
    return found


PGO = os.environ.get('TDU2_PGO', '')
OBJ, MOD = ('objp', 'modp') if PGO else ('obj', 'mod')
ELF = {'gen': 'tdu2-pgo.elf', 'use': 'tdu2-pgo-use.elf'}.get(PGO, 'tdu2.elf')
objs = sorted(p.replace('\\', '/') for p in glob.glob(OBJ + '/*.o'))

# On desktop the game module is its own DLL with the same names as the main program.
os.makedirs(MOD, exist_ok=True)
mine = [o for o in objs if o.startswith(OBJ + '/tdu2_TestDrive2_DLL__')]
names = sorted(set().union(*nm(mine, '--defined-only').values()))
names = [n for n in names if not n.startswith(('_Z', 'DW.', '.'))]
open(MOD + '/dll.syms', 'w').write(''.join(f'{n} tdu2dll__{n}\n' for n in names))
for o in mine:
    subprocess.run([D + 'objcopy.exe', '--redefine-syms=' + MOD + '/dll.syms', o, MOD + '/' + o.split('/', 1)[1]], check=True)
objs = [MOD + '/' + o.split('/', 1)[1] if o in mine else o for o in objs]
print('module', len(mine), 'objects', len(names), 'symbols renamed', flush=True)
subprocess.run([D + 'g++.exe', '-O2', '-fPIE', '-mcpu=cortex-a78c+crypto', '-mtp=soft', '-c',
                'modules_switch.cpp', '-o', MOD + '/modules_switch.o'], check=True)
subprocess.run([D + 'g++.exe', '-std=gnu++23', '-O2', '-fPIE', '-mcpu=cortex-a78c+crypto', '-mtp=soft', '-D__SWITCH__',
                '-IC:/devkitPro/libounce/include', *(['-DTDU2_PGO_GEN'] if PGO == 'gen' else []), '-c', 'crash_switch.cpp',
                '-o', MOD + '/crash_switch.o'], check=True)

# FFmpeg NEON files for codecs the build does not include would count as missing symbols.
defined, undefined = nm(objs, '--defined-only'), nm(objs, '-u')
optional = {o for o in objs if 'aarch64_' in o and o.startswith(OBJ + '/libav')}
keep = set(objs) - optional
while True:
    need = set().union(*(undefined.get(o, set()) for o in keep))
    new = {o for o in optional - keep if defined.get(o, set()) & need}
    if not new:
        break
    keep |= new
# libavutil and libavcodec both compile this file
objs = [o for o in objs if o in keep and not (o.startswith(OBJ + '/libavutil__') and o.endswith('file_open_c.o'))]

cmd = [D + 'g++.exe', '-specs=C:/devkitPro/libounce/switch.specs', '-mcpu=cortex-a78c+crypto', '-mtp=soft',
       '-fPIE', *(['-flto=5', '-O2', '-ffp-contract=off', '-fno-strict-aliasing'] if os.environ.get('TDU2_LTO') else []), '-Wl,--gc-sections', '-Wl,--allow-multiple-definition', '-Wl,--wrap=threadCreate', '-Wl,--wrap=pread',
       '-Wl,--wrap=pthread_detach', '-Wl,--wrap=exit', '-Wl,--wrap=abort', '-Wl,--wrap=diagAbortWithResult',
       *(['-fprofile-generate', '-Wl,--wrap=fopen'] if PGO == 'gen' else []), '-Wl,-Map,tdu2.map', rsp('link.rsp', objs + [MOD + '/modules_switch.o', MOD + '/crash_switch.o']), '-Wl,--start-group',
       '-LC:/devkitPro/portlibs/switch2/lib', '-lvulkan', '-LC:/devkitPro/libounce/lib', '-lnx', '-lpthread',
       '-lm', '-Wl,--end-group', '-o', ELF]
r = subprocess.run(cmd, capture_output=True, text=True, errors='replace')
open('link.log', 'w').write(r.stderr)
print('link exit', r.returncode)
u = sorted(set(re.findall(r"undefined reference to `([^']+)'", r.stderr)))
m = sorted(set(re.findall(r"multiple definition of `([^']+)'", r.stderr)))
print(len(u), 'undefined,', len(m), 'multiple')
for x in u[:50]:
    print(' U', x[:180])
for x in m[:20]:
    print(' M', x[:180])
rest = [l[-300:] for l in r.stderr.splitlines()
        if not any(k in l for k in ('undefined reference', 'multiple definition', 'in function'))]
print('\n'.join(rest)[:2500])
