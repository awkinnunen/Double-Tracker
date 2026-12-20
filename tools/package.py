# SPDX-License-Identifier: GPL-3.0-only
from pathlib import Path
import platform, shutil, subprocess as sp, zipfile, tempfile

root=Path(__file__).resolve().parents[1]
output=root/'dist'
output.mkdir(exist_ok=True)
system={'Darwin':'macOS','Linux':'Linux','Windows':'Windows'}[platform.system()]
destinations={'LV2':'~/.lv2/', 'VST3':{'Linux':'~/.vst3/','Windows':'C:/Program Files/Common Files/VST3/','macOS':'~/Library/Audio/Plug-Ins/VST3/'}[system],
              'AU':'~/Library/Audio/Plug-Ins/Components/'}
juce=root/'vendor/JUCE'
m=juce/'modules'
gfx=m/'juce_graphics/image_formats'
files={'JUCE.md':juce/'LICENSE.md','Steinberg.txt':m/'juce_audio_processors/format_types/VST3_SDK/LICENSE.txt',
       'AudioUnitSDK.txt':m/'juce_audio_plugin_client/AU/AudioUnitSDK/LICENSE.txt',
       'JPEG.txt':gfx/'jpglib/README','PNG.txt':gfx/'pnglib/LICENSE','zlib.txt':m/'juce_core/zip/zlib/README',
       'LV2.txt':root/'dwarf/include/LV2-header-notice.txt'}
for fmt in {'Linux':['LV2','VST3'],'Windows':['VST3'],'macOS':['VST3','AU']}[system]:
    with tempfile.TemporaryDirectory() as temp:
        dest=Path(temp)
        for f in ('COPYING','NOTICES.md','DISCLAIMER.txt'):shutil.copy(root/f,dest)
        (dest/'licenses').mkdir()
        for name,src in files.items():shutil.copy(src,dest/'licenses'/name)
        source=root/'build/native/DoubleTracker_artefacts/Release'/fmt
        bundle='Double Tracker.'+{'VST3':'vst3','LV2':'lv2','AU':'component'}[fmt]
        plug=dest/bundle
        shutil.copytree(source/bundle,plug)
        if system=='macOS':
            sp.run(['codesign','--force','--sign','-','--timestamp=none',plug],check=True)
            sp.run(['codesign','--verify','--strict','--all-architectures',plug],check=True)
        guide=f"""Double Tracker 0.2.1 | {system} {fmt}
Copy the entire {bundle} folder to {destinations[fmt]} and rescan your plug-ins.
Use a stereo track with a centred mono source for full width. Stereo inputs are averaged.
Mix shows the original signal first and the double second. The default is 55:45.
Drag knobs vertically. Double-click to reset. Hold Mono Check to audition the sum.
https://github.com/awkinnunen/Double-Tracker/releases/tag/v0.2.1-docs.1
"""
        (dest/'INSTALL.txt').write_text(guide)
        with zipfile.ZipFile(output/f'DoubleTracker-0.2.1-{system}-{fmt}.zip','w',zipfile.ZIP_DEFLATED) as z:
            for path in sorted(dest.rglob('*')):
                if path.is_file():z.write(path,path.relative_to(dest))
