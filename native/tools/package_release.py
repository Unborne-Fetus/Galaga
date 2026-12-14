#!/usr/bin/env python3
"""Package the built native player without the original Steam installation."""
import argparse
import hashlib
from pathlib import Path
import zipfile

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('executable',type=Path)
    p.add_argument('output',type=Path)
    args=p.parse_args()
    exe=args.executable
    if not exe.is_file(): raise ValueError('Build the native player first')
    if exe.suffix.lower()=='.exe' and exe.read_bytes()[:2]!=b'MZ': raise ValueError('Invalid Windows executable')
    root=Path(__file__).resolve().parents[2]
    instructions=('GALAGA remaster preview\n\n'
        f'Extract the ZIP and run {exe.name}. No external ROM, Unity or Steam installation is needed.\n'
        'Linux packages require SDL2 (Debian/Ubuntu: libsdl2-2.0-0) and glibc 2.39 or newer.\n\n'
        'Enter: 1 player / 2: alternating 2 players / Left or Right (A or D): move / Space or J: fire\n'
        'X: hold for autofire / 5: insert a credit / M: mute / F11: fullscreen\n'
        'Esc or P: pause / Up, Down and Enter: select menu items\n'
        'Tab: overhead or cockpit / F2: original pixels or voxels / F3: audio style\n'
        'Controller: D-pad or stick to move, south button to fire, west to autofire,\n'
        'Start to start/pause, and Back to change cameras.\n\n'
        'High score, camera, arcade graphics and audio settings are saved on this device.\n'
        'Original initials entry and full arcade parity are still being validated.\n\n'
        'The in-game check looks for public releases only, not private previews.\n'
        'https://github.com/Unborne-Fetus/Galaga/releases\n')
    args.output.parent.mkdir(parents=True,exist_ok=True)
    with zipfile.ZipFile(args.output,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as archive:
        archive.write(exe,exe.name)
        archive.writestr('README.txt',instructions)
        archive.write(root/'native/NOTICES.md','NOTICES.md')
        archive.write(root/'native/recovery/steam-data.json','provenance/steam-data.json')
        archive.write(root/'native/recovered/upstream.json','provenance/recovered-code.json')
    print(args.output.name,args.output.stat().st_size,'SHA256',hashlib.sha256(args.output.read_bytes()).hexdigest())

if __name__=='__main__': main()
