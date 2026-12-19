"""Populate the exact sources used by the desktop plug-ins."""
from pathlib import Path
import subprocess as sp, shutil, tempfile
rev = 'ae5144833e852815d61642af87c69b9db44984f7'
dest = Path(__file__).resolve().parents[1]/'vendor/JUCE'
if (dest/'REVISION').exists():
    assert (dest/'REVISION').read_text().strip()==rev
else:
    with tempfile.TemporaryDirectory() as tmp:
        sp.run(['git','init','-q',tmp],check=True)
        for args in [['fetch','--depth=1','https://github.com/juce-framework/JUCE.git',rev],
                     ['checkout','-q','--detach',rev]]:
            sp.run(['git','-C',tmp]+args,check=True)
        dest.mkdir(parents=True,exist_ok=True)
        for name in ['modules','extras/Build','CMakeLists.txt','LICENSE.md','README.md']:
            src=Path(tmp)/name
            if src.is_dir():
                shutil.copytree(src,dest/name)
            else:
                shutil.copy2(src,dest/name)
        (dest/'REVISION').write_text(rev+'\n')
