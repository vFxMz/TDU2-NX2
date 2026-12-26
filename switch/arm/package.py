"""The .nro the console starts, from the linked ELF, in a new builds folder."""
import os, shutil, subprocess, sys

T = 'C:/devkitPro/tools/bin/'
os.chdir(os.path.dirname(os.path.abspath(__file__)))
out = '../builds/' + sys.argv[1]
# Build 21 is version 0.2.1; the overlay takes it from tdu2_version.h.
number = int(sys.argv[1].split('-')[0])
version = f'0.{number // 10}.{number % 10}'
header = open('../port/tdu2-v4/src/tdu2_version.h').read()
if f'"{version}"' not in header:
    sys.exit(f'tdu2_version.h does not say {version}: change it and build again')
os.makedirs(out + '/sd/switch/TDU2-NX2')  # fails if it exists: never overwrite a build
subprocess.run([T + 'nacptool.exe', '--create', 'TDU2-NX2', 'vFxMz', version, 'tdu2.nacp'], check=True)
nro = out + '/sd/switch/TDU2-NX2/TDU2-NX2.nro'
elf = sys.argv[2] if len(sys.argv) > 2 else 'tdu2.elf'
subprocess.run([T + 'elf2nro.exe', elf, nro, '--nacp=tdu2.nacp',
                '--icon=icona.jpg'], check=True)
shutil.copy(elf, out + '/tdu2.elf')
print('nro', os.path.getsize(nro))
