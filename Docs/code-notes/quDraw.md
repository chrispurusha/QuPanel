# quDraw

## §1 Places
What a press or drag works on is one number: channel, setting, index (`qu_place()`). Mute, which the protocol has as a note, has a setting number of its own here.

## §2 Meters
-60 to +18 dBu, put onto SynthLib's meter, which is made for -48 to 0.

## §3 Feeds
`feed()` says what a strip's fader, On, Pre and pan are for the mix chosen. A group takes no level from its channels, only On; what has no send to a mix is shown empty.

## §4 Covered windows
SynthLib's view draws nothing while the window is wholly covered or minimised, so a picture taken of a covered window is blank. The link goes on.

## §5 Layers
Inputs in twelves, then stereo and FX, the mixes, and DCAs with mute groups. Groups and matrix share the mixes' layer where all fit in twelve, as on the Qu-24, and otherwise have their own.

## §6 Tooltips
`qu_tip()` is for a read-out, said as it is drawn. What can be pressed is found from the hits at the end of the frame (`qu_tip_hit()`), by its kind or by its setting's number, so a new setting needs one line in `quDrawTips.c`. The button at the foot turns them off, as the plug-in and Linux have no menu; the choice is kept in the settings as `tooltips`. The foot's own hints stay as they were.
