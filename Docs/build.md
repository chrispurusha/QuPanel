# Building QuPanel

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
