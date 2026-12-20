# SPDX-License-Identifier: GPL-3.0-only
from pathlib import Path
import os, sys, tempfile, subprocess as sp, time, zipfile
import platform
system={'Darwin':'macOS','Linux':'Linux','Windows':'Windows'}[platform.system()]
files=sorted(Path('dist').glob(f'DoubleTracker-0.2.1-{system}-*.zip'))
assert len(files)==(1 if system=='Windows' else 2)
def run(*args,timeout=100):
    sp.run(args,check=True,timeout=timeout)
for path in files:
    with tempfile.TemporaryDirectory() as folder:
        with zipfile.ZipFile(path) as z:
            assert z.read('DISCLAIMER.txt')==Path('DISCLAIMER.txt').read_bytes()
            z.extractall(folder)
        plug,=Path(folder).glob('Double Tracker.*')
        if plug.suffix=='.lv2':
            from rdflib import Graph
            for ttl in plug.glob('*.ttl'):Graph().parse(ttl,format='turtle')
            env=dict(os.environ,LV2_PATH=folder)
            sp.run(['lv2info','urn:plugarikehitys:double-tracker-desktop'],check=True,env=env,stdout=sp.DEVNULL)
            sp.run(['lv2bench','-n','48000','urn:plugarikehitys:double-tracker-desktop'],check=True,env=env)
            continue
        if system=='Windows':
            plug=plug/'Contents/x86_64-win/Double Tracker.vst3'
        if system=='macOS':
            run('codesign','--verify','--strict','--all-architectures',plug)
            run('lipo',plug/'Contents/MacOS/Double Tracker','-verify_arch','x86_64','arm64')
            if plug.suffix=='.component':
                assert os.getenv('RUNNER_ENVIRONMENT')=='github-hosted'
                target=Path('/Library/Audio/Plug-Ins/Components')/plug.name
                assert not target.exists()
                run('sudo','-n','ditto',plug,target)
                run('sudo','-n','touch',target.parent)
                sp.run(['killall','-9','-u',str(os.getuid()),'AudioComponentRegistrar'])
                for i in range(12):
                    time.sleep(2)
                    if 'DbTk' in sp.check_output(['auval','-a'],text=True):break
                run('auval','-v','aufx','DbTk','Awki')
                plug=target
        run(sys.executable,'tests/host.py',plug)
