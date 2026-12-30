# quPlatform

## §1 Zoom
The application sizes its window, the plug-in asks its host. Each gives two functions; both look the window up, as it may have closed while the menu was open.

## §2 A class made at run time
An Objective-C class name belongs to the whole process, and a host may hold this code twice (VST3 and Audio Unit).

## §3 Three systems
`quPlatform.h` is what the panel asks of the system. The Mac's is `quMac.m`, Windows' `quWin.c`, Linux's `platform/linux/quLinux.c`; the windows are `main.m`, `mainWin.c` and `mainLinux.c`. `quLinux.c` is under `platform/` because SynthLib's Linux plug-in build takes the files it finds there.

## §4 Questions drawn in the panel
The Mac has alerts. Elsewhere `quSheet.c` draws the question, the text entry, Help and Zoom over the panel: a plug-in's own dialog can open behind its host or stop it. Return agrees only to a text or an OK. A question that changes something wants a press, as on the Mac.

## §5 Where deleted settings go
The Mac's Trash; on Linux the desktop's, by the freedesktop rules, with its `.trashinfo`. On Windows the Recycle Bin.
