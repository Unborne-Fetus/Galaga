#!/usr/bin/env python3
"""Verify and publish native packages from a successful main workflow run."""
import hashlib
import io
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import zipfile

def gh(*args,**kwargs):
    return subprocess.run(['gh',*args],check=True,**kwargs)

def api(path):
    return json.loads(gh('api',path,capture_output=True,text=True).stdout)

def validate(data,kind):
    with zipfile.ZipFile(io.BytesIO(data)) as package:
        names=set(package.namelist())
        required={'index.html','galaga.js','galaga.wasm','galaga-build.json','NOTICES.md'} if kind=='Web' else {
            'galaga.exe' if kind=='Windows' else 'galaga','README.txt','NOTICES.md',
            'provenance/steam-data.json','provenance/recovered-code.json'}
        if not required<=names: raise ValueError(f'Missing {kind} package files')
        forbidden={'.dll','.rom','.z64','.v64','.n64','.bin','.pck'}
        if any(Path(name).suffix.lower() in forbidden for name in names):
            raise ValueError('Native downloads must not contain the original installation, emulator or program chips')
        if kind=='Windows':
            exe=package.read('galaga.exe')
            if len(exe)<64 or exe[:2]!=b'MZ': raise ValueError('Invalid Windows executable')
            pe=struct.unpack_from('<I',exe,0x3c)[0]
            if exe[pe:pe+4]!=b'PE\0\0' or struct.unpack_from('<H',exe,pe+4)[0]!=0x8664:
                raise ValueError('The Windows player is not x86-64')
        elif kind=='Linux':
            exe=package.read('galaga')
            if exe[:5]!=b'\x7fELF\x02': raise ValueError('The Linux player is not a 64-bit ELF executable')
        elif package.read('galaga.wasm')[:8]!=b'\0asm\x01\0\0\0':
            raise ValueError('The browser game is not valid WebAssembly')
        if kind=='Web':
            identity=hashlib.sha256()
            for name in ('galaga.js','galaga.wasm'):
                identity.update(hashlib.sha256(package.read(name)).digest())
            manifest=json.loads(package.read('galaga-build.json'))
            if not isinstance(manifest,dict) or set(manifest)!={'build','version'} or manifest['build']!=identity.hexdigest() or not isinstance(manifest['version'],str) or not re.fullmatch(r'(?:0|[1-9][0-9]{0,5})(?:\.(?:0|[1-9][0-9]{0,5})){2}',manifest['version']):
                raise ValueError('Browser package cache identity does not match both runtime files')

def main():
    repo=os.environ['GITHUB_REPOSITORY']
    expected_source=None
    if os.environ.get('GITHUB_EVENT_NAME')=='push':
        request=json.loads(Path('.github/native-release.json').read_text(encoding='utf-8'))
        run_id=request['run_id'];tag=request['tag'];expected_source=request['source_sha']
        if not re.fullmatch(r'[a-f0-9]{40}',expected_source) or not re.fullmatch(r'native-v(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)',tag):
            raise ValueError('Invalid automated release source or tag')
    else:
        run_id=os.environ['NATIVE_SOURCE_RUN_ID'];tag=os.environ['NATIVE_RELEASE_TAG']
    if not run_id.isdecimal() or not re.fullmatch(r'native-v[A-Za-z0-9._-]+',tag): raise ValueError('Invalid build ID or native release tag')
    prefix=f'repos/{repo}';run=api(f'{prefix}/actions/runs/{run_id}')
    if run['conclusion']!='success' or run['head_branch']!='main' or run['name']!='Build native Galaga':
        raise ValueError('Publish only a successful native Galaga build from main')
    source=run['head_sha']
    if expected_source is not None and (source!=expected_source or run.get('head_repository',{}).get('full_name')!=repo or run.get('event')!='push'):
        raise ValueError('Automated publishing requires the requested main-branch push build')
    artifacts=api(f'{prefix}/actions/runs/{run_id}/artifacts')['artifacts']
    output=Path('build/release');output.mkdir(parents=True,exist_ok=True)
    files=[];checksums=[]
    for kind in ('Windows','Linux','Web'):
        artifact=next(a for a in artifacts if a['name']==f'Galaga-Native-{kind}' and not a['expired'])
        outer=gh('api',f'{prefix}/actions/artifacts/{artifact["id"]}/zip',capture_output=True).stdout
        if artifact.get('digest')!='sha256:'+hashlib.sha256(outer).hexdigest(): raise ValueError('Actions artifact checksum mismatch')
        filename=f'Galaga-Native-{kind}.zip'
        with zipfile.ZipFile(io.BytesIO(outer)) as archive:
            if archive.namelist()!=[filename]: raise ValueError(f'Unexpected {kind} artifact layout')
            data=archive.read(filename)
        validate(data,kind)
        if expected_source is not None and kind=='Web':
            with zipfile.ZipFile(io.BytesIO(data)) as package:
                version=json.loads(package.read('galaga-build.json'))['version']
            if tag!='native-v'+version:
                raise ValueError('The release tag does not match the packaged version')
        path=output/filename;path.write_bytes(data);files.append(str(path))
        checksums.append(hashlib.sha256(data).hexdigest()+'  '+filename)
    checksum_file=output/'SHA256SUMS.txt';checksum_file.write_text('\n'.join(checksums)+'\n');files.append(str(checksum_file))
    notes=output/'notes.md'
    notes.write_text(
        'The active game is recovered C compiled for Windows, Linux and WebAssembly. '
        'It uses a new SDL host and bundles the reviewed graphics/waveforms. No ROM, '
        'Unity or Steam installation is required. There is no game CPU emulator.\n\n'
        '**Windows:** extract **Galaga-Native-Windows.zip** and run **galaga.exe**. '
        '**Linux:** extract its ZIP and run **galaga** (SDL2 is required). '
        '**Browser:** serve the extracted Web ZIP over HTTP; open **index.html** '
        'and click **Play**, then **Start** or Enter.\n\n'
        'Controls: Enter starts, arrows or A/D move, Space/J fire, X autofires, '
        '5 adds a credit, P pauses, M mutes, F11 toggles fullscreen, Esc closes '
        '(browser: pauses).\n\n'
        'The game logic starts from the public Gyaraga C reconstruction; original '
        'upstream attribution and reviewed Steam-data provenance are included. '
        'The former Godot recreation is archived under legacy/godot.\n\n'
        '**Experimental:** native gameplay, rendered pixels, generated PCM, bonus '
        'life/high-score rules and challenging-stage tables are checked. A scripted '
        'session runs under memory/undefined-behavior sanitizers. Complete arcade '
        'parity, all stages, capture/rescue and audible quality need further validation. '
        'The HUD high score lasts for the running session; initials entry and '
        'persistent high-score storage are unfinished.\n\n'
        f'Source on main: {source}.\n',encoding='utf-8')
    existing=subprocess.run(['gh','release','view',tag,'--repo',repo,'--json','isDraft,targetCommitish'],capture_output=True,text=True)
    if existing.returncode==0:
        release=json.loads(existing.stdout)
        if not release['isDraft'] or release['targetCommitish']!=source: raise ValueError('Use a new tag instead of overwriting a published build')
        gh('release','edit',tag,'--repo',repo,'--notes-file',str(notes))
    else:
        gh('release','create',tag,'--repo',repo,'--target',source,'--title',f'Galaga {tag.removeprefix("native-v")} preview',
            '--notes-file',str(notes),'--draft','--prerelease')
    gh('release','upload',tag,*files,'--repo',repo,'--clobber')
    gh('release','edit',tag,'--repo',repo,'--draft=false','--prerelease')
    print(f'Published https://github.com/{repo}/releases/tag/{tag}')

if __name__=='__main__':main()
