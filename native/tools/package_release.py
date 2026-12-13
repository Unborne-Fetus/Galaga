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
    instructions=('GALAGA native reconstruction — experimental\n\n'
        f'Extract the ZIP and run {exe.name}. No ROM, Unity, Steam installation or extra game files are needed.\n'
        'Linux builds require SDL2 (Debian/Ubuntu: libsdl2-2.0-0).\n\n'
        'Enter: start (adds a credit automatically)\nLeft/Right or A/D: move\n'
        'Space or J: fire\nX: hold for autofire\n5: insert a credit\n'
        'Esc or P: pause menu\nUp/Down and Enter: select menu items\nTab: switch camera\nM: mute\nF11: fullscreen\n\n'
        'Game code is recovered C, compiled for your CPU. There is no CPU emulator.\n'
        'Startup and scripted gameplay, decoded graphics and generated PCM audio are tested.\n'
        'Full arcade timing/parity, all stages and capture/rescue remain under validation.\n'
        'The HUD high score lasts for the running session; initials entry and persistent scores are unfinished.\n\n'
        'Check for Updates in the pause menu for availability, or visit https://github.com/Unborne-Fetus/Galaga/releases\n')
    args.output.parent.mkdir(parents=True,exist_ok=True)
    with zipfile.ZipFile(args.output,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as archive:
        archive.write(exe,exe.name)
        archive.writestr('README.txt',instructions)
        archive.write(root/'native/NOTICES.md','NOTICES.md')
        archive.write(root/'native/recovery/steam-data.json','provenance/steam-data.json')
        archive.write(root/'native/recovered/upstream.json','provenance/recovered-code.json')
    print(args.output.name,args.output.stat().st_size,'SHA256',hashlib.sha256(args.output.read_bytes()).hexdigest())

if __name__=='__main__': main()
