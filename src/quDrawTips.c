/*
 * QuPanel - tooltips: what each setting does, over the thing itself.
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
// Notes: Docs/code-notes/quDraw.md - "// notes §k" refers there.

#include <stdio.h>

#include "quDrawParts.h"
#include "quPlatform.h"
#include "tooltip.h"

#define TIP_BYTES    (400)

static const char * setting_help(int id) {
    switch (id) {
        case QU_MUTE_ID:
            return "Silences it in every mix, until pressed again. Red while it is muted.";

        case eQuFader:
            return "How loud it is. 0 dB passes the level as it comes; the top is 10 dB more. A channel's fader also moves its sends that are set to Post.";

        case eQuSend:
            return "How much of the channel goes to this mix or FX, apart from its own fader. Post sends follow that fader, Pre ones do not.";

        case eQuPan:
            return "Where it sits between left and right. A double click puts it in the centre.";

        case eQuAssign: case eQuLrAssign:
            return "Whether it goes to this mix at all. Off silences it there, and leaves its level as set.";

        case eQuPre:
            return "Where the send is taken. Pre is before the channel's fader, so it stays put when that moves: right for stage monitors. Post follows the fader: right for FX.";

        case eQuPafl:
            return "Listen to this one by itself, before or after its fader as the mixer is set. The mixer only tells of a change, so one lit before you connected shows as off.";

        case eQuGain:
            return "The preamp's gain. Set it so that the loudest parts stay well below the top of the In meter. Too low brings up hiss, too high distorts, and no fader can cure either.";

        case eQuSnakeGain:
            return "The gain of the preamp at the far end of the dSNAKE. Set it so that the loudest parts stay well below the top of the In meter.";

        case eQuUsbTrim: case eQuStereoTrim:
            return "Turns the signal up or down by as much as 24 dB as it comes in, before everything else in the channel. 0 dB leaves it alone.";

        case eQuPhantom: case eQuSnakePhantom:
            return "48 volts for a condenser microphone or an active DI box. Leave it off for anything else. It asks first, as turning it makes a thump.";

        case eQuSnakePad:
            return "Turns a loud signal down before the preamp, for one that distorts with the gain at its lowest.";

        case eQuPolarity:
            return "Turns the signal upside down. Two microphones on one source, such as the top and bottom of a snare, can sound thin together until one of them is turned.";

        case eQuInsertIn:
            return "Puts what is inserted in the channel, an FX unit or the ducker, in or out. What it is, is chosen on the mixer.";

        case eQuDelayIn:
            return "Puts the delay in or out.";

        case eQuDelayTime:
            return "Holds the sound back, to line up speakers or microphones that stand apart. Sound travels about 34 cm in a millisecond.";

        case eQuHpfIn:
            return "The high-pass: takes away what is below its frequency, such as rumble, stand noise and breath.";

        case eQuHpfFreq:
            return "Below this the sound falls away. About 100 Hz clears a voice; higher starts to thin it.";

        case eQuPeqIn:
            return "Puts all four bands of the EQ in or out, to compare the sound with and without them.";

        case eQuLfGain: case eQuLmGain: case eQuHmGain: case eQuHfGain:
            return "How far this band is turned up or down, up to 12 dB either way. 0 dB does nothing. Cutting what is too much often sounds better than adding.";

        case eQuLfFreq: case eQuLmFreq: case eQuHmFreq: case eQuHfFreq:
            return "The middle of what this band changes, or where its shelf begins. Under 100 Hz is depth, 300 Hz is mud, 3 kHz is presence, and over 10 kHz is air.";

        case eQuLfWidth: case eQuLmWidth: case eQuHmWidth: case eQuHfWidth:
            return "How much on either side of its frequency the band takes in, in octaves. Wide is gentle, for tone; narrow picks out one ring or hum.";

        case eQuLfType: case eQuHfType:
            return "A bell changes the sound around its frequency. A shelf changes everything beyond it, as a tone control does.";

        case eQuGeqIn:
            return "Puts the whole graphic EQ in or out.";

        case eQuGeqGain:
            return "Turns this band up or down, up to 12 dB. A narrow cut where a speaker rings or a room booms leaves the rest alone.";

        case eQuGateIn:
            return "The gate turns the channel down while it is quiet, so that noise and spill are not heard between the notes.";

        case eQuGateThresh:
            return "The level that opens the gate. Set it above the noise and below the quietest thing that should be heard.";

        case eQuGateDepth:
            return "How far it is turned down while shut. 10 dB or so sounds natural; 60 dB is as good as silence.";

        case eQuGateAttack:
            return "How fast it opens. Fast keeps the front of a drum; slower avoids a click on bass.";

        case eQuGateHold:
            return "How long it stays open after the sound falls below the threshold. Longer stops it chattering on an uneven sound.";

        case eQuGateRelease:
            return "How slowly it shuts after that. Short is tight; long lets a note die away by itself.";

        case eQuCompIn:
            return "The compressor turns down what is louder than its threshold, so that the level is more even.";

        case eQuCompThresh:
            return "The level above which it turns the sound down. Lower catches more of it: see Reduct. for how much is taken away.";

        case eQuCompRatio:
            return "How firmly it holds what is over the threshold. 2:1 is gentle, 4:1 plain to hear, and inf:1 lets nothing past.";

        case eQuCompGain:
            return "Turns the result back up, to make good what was taken away. Judge the sound at equal loudness, as louder always seems better.";

        case eQuCompAttack:
            return "How soon it turns down. Slower lets the front of a note through, for punch; faster holds the peaks and can dull them.";

        case eQuCompRelease:
            return "How soon it lets go. Short is lively and may pump; long is smooth, and may hold down what follows a loud note.";

        case eQuCompKnee:
            return "Soft starts to turn down a little below the threshold, and is harder to notice. Hard starts at it, and is firmer.";

        default:
            return NULL;
    }
}

static const char * page_help(int page) {
    static const char *const kPages[] = {
        [ePageMixer]      = "Mixer\nThe faders, and the processing of the chosen channel.",
        [ePageScenes]     = "Scenes\nRecalls one of the hundred scenes stored in the mixer.",
        [ePageMeters]     = "Meters\nEvery meter at once.",
        [ePageLibrary]    = "Library\nSettings saved on " QU_THIS ": compare them with the mixer, or put them back.",
        [ePageAutomation] = "Automation\nUp to 32 things on the mixer that your DAW can record and move.",
    };

    return kPages[page];
}

// The name, a line break and the words; the name alone is left out where the thing says it itself
static const char * hit_help(int kind) {
    switch ((tHitKind)kind) {
        case eHitChannel:
            return "Chooses this one, so that its processing is shown above. The name is the one given to it, with its number below.";

        case eHitMix:
            return "Makes the faders the sends to this mix, and the strip beside it its master. Press it again to go back to LR.";

        case eHitLayer:
            return "Layer\nWhich channels are on the twelve faders. It changes only what is shown here, and not the mixer.";

        case eHitTab:
            return "Shows this part of the chosen channel.";

        case eHitScene:
            return "Scene\nChooses this scene. Nothing happens until Recall. Green is the last one recalled.";

        case eHitRecall:
            return "Recall\nRecalls the chosen scene, which replaces the mix as it is now. It asks first.";

        case eHitType:
            return "Compressor type\nPeak answers to the highest instants, RMS to the average level, nearer to what the ear hears. The two Auto types set their own timing from the sound.";

        case eHitSource:
            return "Input source\nWhere the channel's sound comes from: the mixer's own socket, a stage box over dSNAKE, or the computer over USB. It asks first, as the other may be louder.";

        case eHitFlatPeq:
            return "Flat\nPuts the gain of all four bands at 0 dB. It asks first, as it cannot be undone here.";

        case eHitFlatGeq:
            return "Flat\nPuts every band at 0 dB. It asks first, as it cannot be undone here.";

        case eHitRename:
            return "Rename\nGives it a name of up to six letters, kept in the mixer.";

        case eHitConnect:
            return "Connection\nThe mixer takes one connection of this kind. Disconnect leaves it to another program or computer; Connect calls the mixer again.";

        case eHitLock:
            return "Lock\nWhile locked, nothing here moves the mixer. Unlocked, every fader and switch moves the real one at once. It holds for every QuPanel window.";

        case eHitFind:
            return "Find Mixer\nLooks for a Qu mixer on this network, and uses the one it finds.";

        case eHitAddress:
            return "Address\nSays where the mixer is, if it is not found by itself. The mixer's own Network screen shows it.";

        case eHitZoom:
            return "Zoom\nMakes the whole window larger or smaller.";

        case eHitLog:
            return "Log\nWrites what passes between here and the mixer to a file, to go with a report of a problem. Press it again to stop, and see the file.";

        case eHitHelp:
            return "Help\nSays how it all works, at more length.";

        case eHitTips:
            return "Tooltips\nWhether these words appear when the pointer rests on something. The ? key turns them on and off too.";

        case eHitReadAgain:
            return "Read Again\nReads every setting from the mixer again. It changes nothing.";

        case eHitKeep:
            return "Save\nKeeps every setting of the mixer as it is now in a file here. The mixer is only read, and its stored scenes are not part of it.";

        case eHitFile:
            return "Shows how the mixer differs from these saved settings. Nothing is sent.";

        case eHitPart:
            return "Whether this part is compared, and put back with the rest. 48V is left alone unless it is lit.";

        case eHitScope:
            return "Channels\nCompares every channel, or only the one chosen on the Mixer page.";

        case eHitRestore:
            return "Put Back\nSends the settings listed to the mixer. It asks first, and saves the present ones as \"Before restore\", so that there is a way back.";

        case eHitStop:
            return "Stop\nStops here. What was sent stays; \"Before restore\" has how it was.";

        case eHitKeptName:
            return "Rename\nGives the chosen settings another name.";

        case eHitTrash:
            return "Moves the chosen settings to the " QU_BIN ". It asks first.";

        case eHitFolder:
            return "Show Folder\nShows the folder the saved settings are in.";

        case eHitGive:
            return "Assign\nChooses what this control moves. After pressing it, press a fader, a value or a switch on the Mixer page.";

        case eHitGiveUp:
            return "Cancel\nAssigns nothing, and goes back.";

        case eHitTakeAway:
            return "Clear\nThis control then moves nothing.";

        case eHitWhenStopped:
            return "When stopped\nWhether the mixer also follows your DAW while the song is stopped. It is off again each time a project opens, so that opening one moves nothing.";

        case eHitSendAll:
            return "Send the song's values\nPuts every assigned control where the song has it now. It asks first.";

        default:
            return NULL;
    }
}

void qu_tip(double x, double y, double w, double h, const char * text) {
    tooltip_at((tRectangle){{x, y}, {w, h}}, text);
}

// What is under the pointer and can be pressed: over the read-outs, which said theirs as they were drawn
void qu_tip_hit(const tSimpleHit * hit) {
    char         text[TIP_BYTES], name[80];
    const char * help = NULL;

    if ((hit == NULL) || (hit->kind < 0) || !tooltip_wanted(hit->where)) {
        return;
    }
    int          id   = (hit->row >> 8) & 0xFF;

    switch (hit->kind) {
        case eHitValue:
        case eHitFader:
        case eHitSwitch:
            help = setting_help(id);

            if (help != NULL) {
                qu_setting_name(hit->row >> 16, id, hit->row & 0xFF, name, sizeof(name));
                snprintf(text, sizeof(text), "%s\n%s", name, help);
                help = text;
            }
            break;

        case eHitGroup:
            help = (id == eQuDcaGroups) ? "DCA\nWhether the DCA's fader and mute also act on this channel. Its own fader stays where it is."
                                        : "Mute group\nWhether the channel is silenced when the mute group is.";
            break;

        case eHitDot:
            help = (hit->row == 4) ? "High pass\nDrag it sideways for its frequency. Hold Shift for fine steps."
                                   : "EQ band\nDrag it up or down for its gain, and sideways for its frequency. Hold Shift for fine steps.";
            break;

        case eHitPage:
            help = page_help(hit->row);
            break;

        default:
            help = hit_help(hit->kind);
            break;
    }

    if (help != NULL) {
        tooltip_at(hit->where, help);
    }
}
