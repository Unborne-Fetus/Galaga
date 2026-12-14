"""Verify replacement and relaunch against disposable Windows executable copies."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time

runner, replacement = map(Path, sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='Galaga update ') as root:
    directory = Path(root)
    target = directory / 'Galaga current.exe'
    source = directory / 'Galaga replacement.exe'
    marker = directory / 'restart marker.txt'
    shutil.copyfile(runner, target)
    shutil.copyfile(replacement, source)
    env = {**os.environ, 'GALAGA_TEST_RESTART_MARKER': str(marker)}
    # Redirect to open files rather than pipes inherited by the relaunch.
    with (directory / 'apply.log').open('wb') as log:
        subprocess.run([str(target), str(source)], env=env, stdout=log, stderr=log,
                       check=True, timeout=30)
    deadline = time.monotonic() + 30
    while time.monotonic() < deadline:
        if marker.exists() and marker.read_text() == 'updated executable launched':
            if not list(directory.glob('gup*.bak')):
                break
        time.sleep(.1)
    else:
        raise AssertionError('The replacement did not restart and finish cleanup: ' + (directory / 'apply.log').read_text(errors='replace'))
    assert target.read_bytes() == source.read_bytes(), 'Installed executable differs'
    print('WINDOWS UPDATE PASS: replaced and restarted the disposable copy')
