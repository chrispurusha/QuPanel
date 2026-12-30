# quRestore

## §1 One at a time
A restore is on a thread of its own, one in a process whatever the number of windows. It edits through quLink like a finger on a fader, so the lock, the list of what may be sent and the loss of the mixer hold as they do there. The link must outlive it: `qu_restore_end()` comes first.

## §2 The pace
One each 4 ms or so, and no more than 32 waiting in the link: some 360 a second against software. The mixer itself sends its state at about 2400 a second; how fast it takes edits is not known.

## §3 Reading it again
The link's picture already shows what was sent, so only a fresh state from the mixer proves anything. A copy joined to another gets its state from that copy, which would only repeat what it was told: there the panel says the settings were sent and could not be read back.
