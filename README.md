# QuPanel

[![QuPanel: your Qu mixer, on your computer. For Mac, Windows and Linux](Docs/QuPanel-promo.png)](https://github.com/chrispurusha/QuPanel)

A native panel for the Allen & Heath Qu mixers (Qu-16, Qu-24, Qu-32, Qu-Pac and Qu-SB), over the network.
It is an application for Mac, Windows and Linux, and an effect plug-in (VST3, and Audio Unit on the Mac) that opens the same window from a track.

> **This is an early beta, and it controls your actual mixer.**
>
> - QuPanel starts **Locked**, and changes nothing until you unlock it. Once unlocked, a fader, mute or preamp gain you move in the window moves on the mixer straight away. Only 48V, an input's source, Flat and scenes ask first.
> - It has been used with one real mixer, a Qu-24 with firmware 1.99. There only a fader, a pan and an EQ gain have been changed; everything else was tested against a mixer simulated in software.
> - The Qu-16, Qu-32, Qu-Pac and Qu-SB are supported from Allen & Heath's published document, but **nobody has tried them yet**.
>
> Please try it first with your amplifiers and speakers switched off, and never for the first time during a show.

**The easiest way to install it is with [ChrisPurushaInstaller](https://github.com/chrispurusha/ChrisPurushaInstaller)**, which also keeps it up to date and can remove it.
Or download it from the [releases page](https://github.com/chrispurusha/QuPanel/releases) and follow the "Read Me First.txt" inside:

| | |
|---|---|
| Mac | `.dmg`: macOS 12 or later, Apple silicon or Intel. Application, VST3 and Audio Unit |
| Windows | `-windows.zip`: Windows 10 (1809) or later. `x64` for an ordinary PC, `arm64` for Windows on ARM. Application and VST3 |
| Linux | `-linux.tar.gz`: glibc 2.31 or later (Ubuntu 20.04, Debian 11), X11 or XWayland. Intel and ARM. Application and VST3 |

## Do you have a Qu-16, Qu-32, Qu-Pac or Qu-SB?

Your help would settle what a document cannot. Looking is enough: QuPanel starts **Locked**, and changes nothing on the mixer until you unlock it.

1. Connect, leave it locked, and compare the window with the mixer: the channels, groups and mixes it shows, the fader positions, and the meters on the **Meters** page with a signal on one channel at a time.
2. Press **Log**, wait ten seconds, and press it again. It writes a text file with the mixer's settings and meters, without your channel names or network addresses, and shows you where it is.
3. [Open an issue](https://github.com/chrispurusha/QuPanel/issues/new/choose) with the model, its firmware, what was right and what was not, and the file if you are happy to share it.

A Qu-24 with other firmware is worth a report too.

## Do you use Windows or Linux?

Those versions are new and have only been tried on two test machines, with a mixer in software. A report that it works is as useful as one that it does not. Please [open an issue](https://github.com/chrispurusha/QuPanel/issues/new/choose) with your system and its version, your DAW if you used the plug-in, and the mixer's model: does it start, find the mixer, and show it as it is?

![QuPanel with a Qu-24 in software](Docs/qupanel.png)

- **Mixer**: faders for the inputs, stereo inputs, FX, mixes, groups, matrix, DCAs and mute groups, with mute, PAFL, pan, name and meter; or the sends to any mix or FX on the same faders. Above them, the chosen channel: preamp, high-pass, gate, PEQ with its curve, GEQ, compressor, delay and routing.
- **Scenes**: recall one of the hundred, after a question. **Meters**: all of them at once.
- **Library**: save the mixer's settings in a file on your computer, see later what differs, and put all or part of it back. It asks first, and saves the present settings before sending anything. 48V only if asked for. The mixer's stored scenes and its FX units' own settings cannot be put back.
- **Automation**, in the plug-in: 32 controls your DAW can record and play. Assign each to a fader, a send, a mute, an EQ gain and so on by pressing it. The mixer follows only while the song plays, and never when a project opens.
- It finds the mixer on the network by itself. **Find Mixer** looks again, **Address...** says where it is.
- **It starts locked.** While it says Locked nothing here reaches the mixer; press the button to allow changes. 48V, an input's source, Flat and scenes always ask first.
- **Log** writes what passes between QuPanel and the mixer to a text file, to go with a report. Nothing is sent anywhere.
- One connection serves every QuPanel window and plug-in on the computer. **Disconnect** leaves it to another program.

## Building

For the Mac it needs macOS 12 or later, Xcode's command line tools, and [SynthLib](https://github.com/chrispurusha/SynthLib) checked out beside this folder; for the VST3, the VST3 SDK too. SynthLib's `Docs/build.md` says how.

    ./do-build                      the application, installed in /Applications
    ./do-plugin                     the plug-ins, installed
    ./do-test                       the checks, against a mixer in software; about 20 seconds
    ./do-test host                  the Audio Unit in a small host
    ./do-build --test               a build for scripted presses: it edits no real mixer (Docs/code-notes/tests.md)
    ./do-uncrustify                 after any edit
    tools/do-windows                Windows, x64 and arm64, built on a Mac: application and VST3
    ../SynthLib/tools/do-linux-app .      Linux, x86_64 and aarch64, built on a Mac: the application
    ../SynthLib/tools/do-linux-plugin .   and the VST3
    ./do-release beta               the .dmg, the Windows .zip and the Linux .tar.gz, on the Desktop

The first time, macOS asks whether QuPanel may use the local network: press Allow. If it was refused, change it in System Settings, Privacy & Security, Local Network.

More: [design](Docs/design.md), [todo](Docs/todo.md), notes on each file in `Docs/code-notes`.

## State of it

| | |
|---|---|
| Qu-24, firmware 1.99 | Reads and shows the real mixer. A fader, a pan and an EQ gain were changed on it and read back. Every other edit, and putting saved settings back, only on a mixer in software |
| Qu-16, Qu-32, Qu-Pac, Qu-SB | Only on a mixer in software, made from the same document as QuPanel itself, so it would share any mistake |
| Windows | Windows 11 on ARM, the ARM and the Intel build, with a mixer in software. The plug-in in a test host. Not yet on an ordinary PC, in a DAW or with a real mixer |
| Linux | Ubuntu on ARM, with a mixer in software. The plug-in in REAPER. The Intel build passes the same checks, but its window has not been seen |
| The Mac plug-ins | Only in test hosts |

If a mixer sends another number of meters than expected, QuPanel shows none and says so.

## Support

If this is useful to you, you can [buy me a coffee](https://www.buymeacoffee.com/chrispurusha).

## Licence

GPL v3 or later: [LICENSE](LICENSE). Others' work it uses: [THIRD_PARTY.md](THIRD_PARTY.md).

## Trademarks

Allen & Heath, Qu and Qu-Pad are trademarks of Allen & Heath Ltd. This project is not affiliated with or endorsed by them.

## Working with LLMs

Development uses LLM assistance as a tool for research, coding, debugging and experimentation.
