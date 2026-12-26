"""Compile the whole game for the console (AArch64), taking the file list from the PC arena build.

python build_arm.py [target ...]   objects in obj/, one .log each, failures in failed.txt
"""
import collections, glob, os, re, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor

R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace(os.sep, '/')
SDK = R + '/shiftglue-sdk'
B = R + '/port/tdu2-v4/out/build/win-amd64-release'
D = 'C:/devkitPro/devkitA64/bin/aarch64-none-elf-'
os.chdir(R + '/arm')
os.makedirs('obj', exist_ok=True)
os.makedirs('tmp', exist_ok=True)
os.environ['TMP'] = os.environ['TEMP'] = R + '/arm/tmp'

ARCH = ('-O2 -fPIE -mcpu=cortex-a78c+crypto -mtp=soft -ffp-contract=off -fno-strict-aliasing '
        '-D__SWITCH__ -D__SWITCH2__ -DREX_ARENA_MEMORY=1 -DREX_ARENA_BARRIER=1 -DNDEBUG').split()
GENERATED = ['tdu2_TestDrive2_DLL', 'tdu2_recomp']
TARGETS = GENERATED + [
    'tdu2', 'rexcore', 'rexfilesystem', 'rexruntime', 'rexaudio', 'rexinput', 'rexgpu-fh1', 'rexui',
    'tiny-aes', 'aes128', 'mspack', 'o1heap', 'imgui', 'libavutil', 'libavcodec', 'xxhash', 'disasm',
    'fmt', 'SPIRV-Tools-static', 'SPIRV-Tools-opt', 'GenericCodeGen', 'MachineIndependent', 'glslang',
    'OSDependent', 'OGLCompiler', 'SPIRV']
POSIX = ['atomic_posix', 'clock_posix', 'dbg_posix', 'dynlib_posix', 'fiber_posix', 'filesystem_posix',
         'socket_posix', 'system_posix', 'threading_posix', 'platform/console_posix',
         'platform/env_posix', 'memory_switch', 'mapped_memory_switch', 'faults_switch', 'posix_switch']
SKIP = re.compile(r'(_win|_win32|_win_cpp|xinput_input_driver|huge_page_code|surface_win|/Windows/ossource)\.cpp$'
                  r'|/console_win|/env_win')
DROP = re.compile(r'-D(WIN32_LEAN_AND_MEAN|NOMINMAX|REX_PLATFORM_WINDOWS|REX_RUNTIME_IMPORTS|'
                  r'SPDLOG_COMPILED_LIB|REX_HAS_LSFG|SPIRV_WINDOWS|SPIRV_TOOLS_SHAREDLIB|'
                  r'SPIRV_Tools_shared_EXPORTS|GLSLANG_OSINCLUDE_WIN32|\w+_EXPORTS)')


# Profile guided build (TDU2_PGO=gen: records while the game is played; use: built from the records).
PGO = os.environ.get('TDU2_PGO', '')
OBJ = 'objp' if PGO else 'obj'
PGO_FLAGS = []
if PGO:
    os.makedirs(OBJ, exist_ok=True)
    common = ['-fno-profile-values', '-fprofile-prefix-path=' + os.getcwd()]
    if PGO == 'gen':
        PGO_FLAGS = ['-fprofile-generate=/switch/TDU2-NX2/pgo'] + common
    else:
        PGO_FLAGS = ['-fprofile-use=' + os.path.join(os.getcwd(), 'pgo'), '-fprofile-partial-training',
                     '-fprofile-correction', '-Wmissing-profile', '-Wno-error=coverage-mismatch'] + common


def ninja_targets():
    lines = open(B + '/build.ninja').read().replace('$\n', '').split('\n')
    found = collections.defaultdict(list)
    i = 0
    while i < len(lines):
        m = re.match(r'build (.*?\.obj): (\S+) (.*)', lines[i])
        if not m:
            i += 1
            continue
        variables = {}
        j = i + 1
        while j < len(lines) and lines[j].startswith('  '):
            key, _, value = lines[j].strip().partition(' = ')
            variables[key] = value
            j += 1
        source = m.group(3).split(' |')[0].split(' ')[0].replace('$:', ':').replace('\\', '/')
        target = re.search(r'CMakeFiles/([^/]+)\.dir', m.group(1).replace('\\', '/')).group(1)
        found[target].append((source, variables))
        i = j
    return found


def adapt(found):
    core = found['rexcore'][0][1]
    found['rexcore'] += [(f'{SDK}/src/core/{n}.cpp', core) for n in POSIX]
    found['rexui'] += [(SDK + '/src/ui/sdl_switch.cpp', found['rexui'][0][1])]
    unix = dict(found['OSDependent'][0][1])
    unix['DEFINES'] = unix.get('DEFINES', '') + ' -DGLSLANG_OSINCLUDE_UNIX'
    found['OSDependent'] = [(SDK + '/thirdparty/glslang/glslang/OSDependent/Unix/ossource.cpp', unix)]
    ffmpeg = SDK + '/thirdparty/FFmpeg/'
    for t in ('libavutil', 'libavcodec'):
        v = found[t][0][1]
        arm = glob.glob(ffmpeg + t + '/aarch64/*.c') + glob.glob(ffmpeg + t + '/aarch64/*.S')
        found[t] = [x for x in found[t] if '/x86/' not in x[0]] + [(f.replace('\\', '/'), v) for f in arm]
    for t in ('SPIRV-Tools-static', 'SPIRV-Tools-opt'):
        found[t] = [(s, dict(v, DEFINES=v.get('DEFINES', '') + ' -DSPIRV_LINUX')) for s, v in found[t]]


def job(target, source, v):
    c = source.endswith(('.c', '.S'))
    ours = target.startswith(('rex', 'tdu2'))
    defines = [x.replace('\\"', '"') for x in v.get('DEFINES', '').split() if not DROP.match(x)]
    defines.append('-DSPDLOG_NO_TZ_OFFSET')
    if not c:
        defines.append('-fno-char8_t')
    defines.append('-DVULKAN_HPP_ENABLE_DYNAMIC_LOADER_TOOL=0')
    if not c and ours and target not in GENERATED:
        defines += ['-include', R + '/compat/switch_compat.h']
    if target in GENERATED:
        folder = 'testdrive2_dll' if target.endswith('DLL') else 'default'
        defines += ['-include', f'{R}/port/tdu2-v4/generated/{folder}/tdu2_pch.h']
    includes = [x for x in v.get('INCLUDES', '').replace('-isystem ', '-isystem').split()
                if 'atomics/win32' not in x]
    includes += ['-IC:/devkitPro/libounce/include', '-idirafter' + R + '/compat']
    std = '-std=gnu17' if c else ('-std=gnu++23' if ours else '-std=gnu++17')
    name = re.sub(r'[^A-Za-z0-9]+', '_', source.split('TDU2-NX/switch/')[-1])
    obj = f'{OBJ}/{target}__{name}.o'
    # TDU2_LTO=1: whole-program inlining for the runtime (not the game code, whose symbols
    # link_arm.py renames). Delete objp/rex* when switching: the freshness check ignores flags.
    lto = ['-flto', '-ffat-lto-objects'] if os.environ.get('TDU2_LTO') and target.startswith('rex') else []
    command = [D + ('gcc.exe' if c else 'g++.exe'), std] + ARCH + lto + (PGO_FLAGS if ours else []) + defines + includes + ['-c', source, '-o', obj]
    return target, source, obj, command


def fresh(obj):
    """True when the object is newer than every file it was made from."""
    if not os.path.exists(obj) or not os.path.exists(obj + '.d'):
        return False
    made = os.path.getmtime(obj)
    text = open(obj + '.d', errors='replace').read().replace('\\\n', ' ')
    deps = re.split(r'(?<!\\)\s+', text.split(': ', 1)[-1].strip())
    return all(os.path.exists(p) and os.path.getmtime(p) <= made for p in (d.replace('\\ ', ' ') for d in deps))


def compile_one(j):
    target, source, obj, command = j
    if fresh(obj):
        return target, source, 0
    if os.path.exists(obj):
        os.remove(obj)
    command = command + ['-MMD', '-MF', obj + '.d']
    r = subprocess.run(command, capture_output=True, text=True, errors='replace')
    if r.returncode and 'uses setjmp' in r.stderr:  # GCC refuses musttail there
        r = subprocess.run(command + ['-DREX_NO_MUSTTAIL'], capture_output=True, text=True, errors='replace')
    open(obj + '.log', 'w', encoding='utf-8').write(r.stderr)
    if r.returncode:
        print('FAIL', target, source.split('/')[-1], flush=True)
    return target, source, r.returncode


found = ninja_targets()
adapt(found)
targets = sys.argv[1:] or TARGETS
jobs = [job(t, s, v) for t in targets for s, v in found[t] if not SKIP.search(s)]
print(len(jobs), 'files', flush=True)
start = time.time()
results = []
with ThreadPoolExecutor(5) as pool:
    for n, result in enumerate(pool.map(compile_one, jobs), 1):
        results.append(result)
        if n % 25 == 0:
            print(f'{n}/{len(jobs)} {int(time.time() - start)} s', flush=True)
for t in targets:
    mine = [r for r in results if r[0] == t]
    print(t, len(mine), 'files,', sum(1 for r in mine if r[2]), 'failed')
open('failed.txt', 'w').write('\n'.join(f'{t} {s}' for t, s, c in results if c))
print('DONE', int(time.time() - start), 's')
