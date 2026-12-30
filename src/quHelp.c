/*
 * QuPanel - what the Help button says.
 *
 * Copyright (C) 2026 Chris Turner <chris_purusha@icloud.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
// Notes: Docs/code-notes/quPlatform.md - "// notes §k" refers there.


#include "quPlatform.h"

#if defined (__APPLE__)
#define NOT_FOUND    "If nothing is found, look in System Settings, Privacy & Security, Local Network, and allow QuPanel (or your music program, for the plug-in)."
#else
#define NOT_FOUND    "If nothing is found, see that this computer and the mixer are on the same network, or give the address."
#endif

const char *const gQuHelp =
    "QuPanel shows and works an Allen & Heath Qu mixer over your network. It is made on a Qu-24; the Qu-16, Qu-32, Qu-Pac and Qu-SB follow Allen & Heath's document and are untried.\n\n"
    "LOCKED: while the button at the top says Locked, this panel only looks: nothing pressed or dragged here reaches the mixer. Press it to allow changes. From then on every fader, switch and curve here moves the real one, at once. The lock is shared by every QuPanel window on " QU_THIS ".\n\n"
    "FADERS: choose which channels they are with the buttons at the lower left. Choose LR or a mix on the right: with a mix chosen the strips turn blue, and the faders are the channels' sends to it. The strip on its own at the right is the master of what is chosen.\n\n"
    "PROCESSING: click a channel's name to choose it. Its preamp, gate, EQ, compressor and routing are above, by the buttons at the upper left.\n\n"
    "Drag a fader up or down, and a value left or right; a drag never makes a jump. Hold Shift for fine steps. Or click it, type a value and press Return. A double click puts an EQ gain or a pan in the middle.\n\n"
    "48V, a change of input source, Flat, and recalling a scene ask first.\n\n"
    "LIBRARY: Save keeps every setting of the mixer in a file on " QU_THIS ", without changing anything. Choose one later to see what differs, and Put Back sends those settings to the mixer. It asks first, and saves the present settings as \"Before restore\", so there is a way back. Choose which parts, and every channel or one. 48V is left alone unless you light it. The mixer's hundred stored scenes are not part of this.\n\n"
    "AUTOMATION, in the plug-in: assign up to 32 controls to things on the mixer, and your DAW can record and play them. The mixer follows while the song plays and QuPanel is unlocked; opening a project moves nothing. Open the plug-in's window once after loading, so that it connects.\n\n"
    "FINDING THE MIXER: it is looked for on this network by itself. Press Find Mixer to look again, or Address to say where it is. " NOT_FOUND "\n\n"
    "The mixer has one connection of this kind. Press Disconnect to leave it to another program or computer. QuPanel windows and plug-ins on " QU_THIS " share one between them.\n\n"
    "LOG: for reporting a problem, above all with a model other than the Qu-24. It writes what passes between QuPanel and the mixer to a text file, until pressed again. It has the mixer's settings and meters in it, but not your channel names or network addresses.\n\n"
    "The mixer says when a PAFL is changed but not how it stood before, so one lit before you connected shows as off here.";
