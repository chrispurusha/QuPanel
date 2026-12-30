# Release notes, draft for the first beta

QuPanel is a native Mac panel for the Allen & Heath Qu mixers: an application, and a plug-in (VST3 and Audio Unit) that opens the same window from a track and can automate 32 of the mixer's controls.

**This is early, and it moves a real mixer.** It starts locked. Unlocked, faders, mutes, preamps and 48V are live. Try it with the amplifiers off first, and not during a show.

**Do you have a Qu-16, Qu-32, Qu-Pac or Qu-SB? Please help test it.** Only a Qu-24 (firmware 1.99) has been tried. The others follow Allen & Heath's published document and have never met the real mixer. Looking is enough, and safe while it says Locked:

- Does it find the mixer, and show the right model, channels, groups and mixes?
- Are the faders where the mixer has them, and does each meter move for the right channel?
- Press **Log**, wait ten seconds, press it again, and add the file to [an issue](https://github.com/chrispurusha/QuPanel/issues/new/choose). It leaves out channel names and network addresses.

Not yet tried on any real mixer: putting saved settings back, recalling scenes, and most kinds of edit.
