# quLog

## §1 What is in it, and what is not
For a report from somebody whose mixer is not here. Every setting, mute and scene that comes or goes, the greeting, the connection's states and what was refused. Not the channel names (only how long each is) and not the mixer's address. A system exclusive message that is not understood is written as it came, up to 64 bytes, and could hold a name; the question before logging says so. Off at every start, never remembered. The files are in `~/Library/Logs/QuPanel`, and one ends at 20 MB.

## §2 Meters
One frame every five seconds, all of it: where a channel's meter is can be told from a signal on that channel alone.
