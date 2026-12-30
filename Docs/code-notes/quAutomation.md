# quAutomation

## §1 What a load sends
Hosts give all values when they open a project, and some again when they start the plug-in, perhaps already playing. `qu_automation_loaded()` is called at both; for a second after it values are taken as where things stand, and not sent. Only a change after that counts.
So a lane that is flat at the value the project was saved with never sends: Send Song's Values is for that.

## §2 Two threads
The host's sets `given`; its audio thread decides in `qu_automation_block()` and leaves a value in `want`; the plug-in's own thread sends it. Nothing on the audio thread waits. A value that cannot be sent, as when locked, is dropped, not saved up.

## §3 Hands
The pump sends all that the song moves, so any other change of an assigned control was somebody's hand: the host is told. The host says it back a little later, by when the hand may be further on, so for 0.4 s after a move the host is not listened to for that control. Changes that come with a whole state (after a scene, a restore, a new connection) are nobody's hand.
The same thing given in two copies of the plug-in is a hand to the other copy.
