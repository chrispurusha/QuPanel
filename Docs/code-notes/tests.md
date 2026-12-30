# Tests

## §1 do-test
`quTest`: messages, model and laws on `test/state.hex`: the messages of a real Qu-24's state, in its order, with neutral values and no names. `quLinkTest`: reading, editing, relay, finding and losing the mixer, against `quPretend`; each with the address and undefined behaviour checks and again with the thread checks. All on 127.0.0.1.

## §2 Scripted presses
`./do-build --test`, then for example

    build/quPretend test/state.hex 51510 &
    QUPANEL_SCRIPT=presses.txt QUPANEL_ADDRESS=127.0.0.1:51510 QUPANEL_UNLOCKED=1 build/test/QuPanel.app/Contents/MacOS/QuPanel

The mixer prints each change. A line is one tick (0.05 s): `live` waits for the mixer; `press`, `drag`, `release`, `click`, `point` x y; `lost` a release that never came; `answer` text, or `no`, for the next question; `choose` item for the next menu; `type` text; `keyed` GLFW code; `size` w h; `shot` path; `wait` ticks; `say`, `status`. It has its own settings, and edits only a mixer on this Mac. `QUPANEL_SEARCH` is a port to look for on this Mac only; 0 looks on the network, as the real one does. `QUPANEL_RELAY` is the relay's port.

`QU_PLUGIN_TEST=1 ./do-plugin` builds the plug-ins the same way, for G2Alike's `tools/vst3host`.

`QUPANEL_AUTOMATION=1` gives the window a host in small: `song on` or `off`, `param` control value.

## §3 The Audio Unit in a host
`./do-test host` builds the test plug-in and opens, plays and stops a project with it against the pretended mixer. It registers its own build, so the installed one is not used.

## §4 The other models
`quPretend` takes a model's name in place of the file (`build/quPretend Qu-32 51510`) and makes up a state with everything `qu_may_edit()` lists. `quLinkTest` changes every setting of each model and looks for all of them to arrive, and nothing else. `quBlocks.h` has the document's meter blocks as listed, apart from the offsets in `quModel.c`, so the two check each other. None of this shows that the document is right.
