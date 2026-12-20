"""Pack the tagged checkout together with the build-time JUCE sources."""
from pathlib import Path
import subprocess as sp, zipfile
base=Path('DoubleTracker-0.2.1')
paths=[Path(p) for p in sp.check_output(['git','ls-files','-z']).decode().split('\0') if p]
paths.extend(sorted(Path('vendor/JUCE').rglob('*')))
assert Path('vendor/JUCE/REVISION') in paths
Path('dist').mkdir(exist_ok=True)
with zipfile.ZipFile('dist/DoubleTracker-0.2.1-source.zip','w',zipfile.ZIP_DEFLATED) as z:
    for p in paths:
        if p.is_file() and '__pycache__' not in p.parts:z.write(p,base/p)
