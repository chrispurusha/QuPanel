# To do

- The Qu-16, Qu-32, Qu-Pac and Qu-SB on the real thing: channels, FX sends, groups, matrix, and the order and number of meters
- A restore on the real mixer: does it take some 360 settings a second?
- Restoring the FX units' own settings, once those numbers are understood
- Windows and Linux with a real mixer, on ordinary PCs, and the plug-in in DAWs there; the Intel Linux window has not been seen
- The plug-in in a real host, and resizing it there
- Check the assumed curves on the mixer: high-pass slope, shelves, compressor ratio
- A second caller on the real mixer: refused or hung up on?
- Can Qu-Pad stay connected at the same time?
- FX units' own settings (0x48 and 0x49 come for FX 2 to 4; the rest are not in the document)
- What 0x47 and 0x56 are: seen in the state, not in the document, never sent
- The dSNAKE patch (0x5D), which is not in the state
- A strip layer of one's own choosing, as on the mixer
- Copy and paste of a channel's processing
- Undo and redo, in the application and for what is not assigned
- Automation in a real DAW: recording a hand move, playing it back, and what the DAW's undo does with it
- To consider: an emulated mixer. `test/quPretend.c` already speaks the network side; a step up would be a demo mode in the app, or one that passes audio through the modelled EQ, dynamics and faders
