# SPDX-License-Identifier: GPL-3.0-only
"""Avoid a removed Screen Capture API in JUCE 7's build helper and native editor."""
from pathlib import Path
path=Path(__file__).resolve().parents[1]/'vendor/JUCE/modules/juce_gui_basics/native/juce_Windowing_mac.mm'
text=path.read_text()
begin=text.index('static Image createNSWindowSnapshot (NSWindow*')
end=text.index('Image createSnapshotOfNativeWindow',begin)
# Only affects the optional native window snapshot facility, unused by these effects.
replacement="""static Image createNSWindowSnapshot (NSWindow*)
{
    // Modified by awkinnunen, December 2026. No window capture on macOS.
    return {};
}

"""
if text[begin:end]!=replacement:
    assert 'CGWindowListCreateImage' in text[begin:end]
    path.write_text(text[:begin]+replacement+text[end:])
