# Design

## What it is

The Qu's published MIDI protocol over TCP (port 51325) carries almost everything a remote panel needs. QuPanel is that protocol, a model of the mixer, and a window. Everything is C but the Mac's own dialogs, menus and window. Windows and Linux compile the same files, drawn by SynthLib's OpenGL backend.

| Files | |
|---|---|
| `quProtocol` | The messages: a parser and the writers. No sockets |
| `quModel` | The mixer as last heard, and what may be sent at all |
| `quLaws` | What a value of 0 to 127 means: dB, Hz, ms; the EQ's curves |
| `quLog` | The debug log |
| `quFind` | Finding the mixer on the network |
| `quLink` | The connection, on a thread of its own, and its sharing between programs |
| `quApp` | The process's one connection and what is remembered |
| `quDraw`, `quDrawChannel`, `quDrawPages` | The window |
| `quNet.c`, `quFiles.c` | Sockets and files, where the systems differ |
| `quMac.m`, `main.m` | The Mac: dialogs, menus, the application |
| `quSheet.c` | Windows and Linux: questions, text entry, help and zoom, drawn in the panel |
| `quWin.c`, `mainWin.c` | Windows: folders, menus, the application |
| `platform/linux/quLinux.c`, `mainLinux.c` | The same for Linux |
| `plugin/quPlugin.c` | The plug-in |
| `test/quPretend` | A mixer in software: replays a state with the messages of a real Qu-24 and values of no one's, or makes one up for any model; takes edits, sends meters |

## Never moving the mixer by accident

The same connection moves faders, phantom power and scenes, and needs no password.

1. **Locked** is how it starts, and is remembered. The link itself refuses an edit while locked, not only the window.
2. Nothing is sent when the mixer connects but questions: the state, and meters on. No value here is ever "restored" to the mixer.
3. An edit is refused unless the mixer is live, its state has been read, and `qu_may_edit()` lists that parameter for that channel. The remote shutdown has no writer.
4. Edits not yet sent when a connection is lost are dropped, never sent later.
5. A drag moves from where the fader is; it never jumps to the pointer. A drag whose release was lost ends by itself.
6. 48V, an input's source, Flat and scene recall ask, with Cancel on the Return key.
7. A test build edits only a mixer on this computer.

## The five models
Channel, setting and send numbers mean the same on all; what differs is how many there are, and where each meter is. One table in `quModel.c` holds that, chosen by the number in the mixer's greeting, and everything else asks it. A model not in the table is shown as a Qu-24 and says "unknown model". See `code-notes/quModel.md` §3.

## The library
Files of the mixer's current settings, in `~/Library/Application Support/QuPanel/Library`: one is written only when asked, or before a restore. Saving and comparing only read. A restore sends what differs and nothing else, after a question naming how many; locked, it does nothing. It reads the mixer again at the end and says what did not take. The protocol gives only the current mix, so the hundred stored scenes are out of reach short of recalling each.

## One connection for many windows

The mixer takes one such connection. Windows in one process share it. The first process to connect also listens on 127.0.0.1:51327, and the others join it there, seeing the same state and one lock. It is never open to the network, as anything that reaches it moves the mixer. When the first one quits, another takes over.

## The plug-in
An effect that passes its track through untouched, with no latency: a window beside the music, and 32 parameters that move nothing until the user gives each something on the mixer. A project keeps which moves what, and never the mixer's settings.

Opening a project must not move the mixer. A host sends every saved value when it loads, and many again when they start, so:
- the mixer is not even called until the plug-in's window is opened once in the session; then it stays, window or not, while anything is assigned;
- what comes with a load, and for a second after it, is only noted;
- after that a value counts only if it changed, the song is playing, and QuPanel is unlocked. The user may let it count while stopped too; that is off again at the next opening. A bounce sends nothing;
- what asks a question when pressed by hand (48V, sources, scenes) cannot be assigned, nor PAFL, names and groups.

A control moved by hand, here or on the mixer, is told to the host, so it can be recorded.

## Read from the real mixer (Qu-24, V1.99)

- 4108 values for 3758 different settings, 55 names and the mutes, in about 1.7 s. Most have index 0 where the document says 7.
- 830 meters, about 26 times a second. See `code-notes/quProtocol.md` §2 for the order, which the document gets partly wrong.
- **After a connection that was reset, it took no call for about 25 seconds.** See `code-notes/quLink.md` §6.
- The search (every address of the network, once) leaves it undisturbed: its pings and calls were all answered during one.

- First live edits, 2026-12-30, on the silent Ch 24: fader, pan and LF gain, each read back over a new connection, then put back. All as asked, and nothing else in the state had changed.

## Assumed, not measured

The high-pass is drawn at 12 dB an octave; the shelves' shape; the compressor's ratio law; how a real Qu treats a second caller (both ways are shown as "in use"); whether Qu-Pad can stay connected meanwhile.
