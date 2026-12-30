# quLink

One thread for the socket, the relay and its guests. The window queues edits and reads the model.

## §1 Guests
Other processes on this Mac (design.md). A guest is given the state as the mixer would, then every change; its edits pass the same checks as our own.

## §2 In use
A mixer that opens and hangs up, or says nothing. Tried again quietly.

## §3 The lock
One for every copy joined: locking anywhere locks all.

## §4 Held values
The mixer repeats an edit back a moment later. During a drag that echo is older than the fader here, so for 0.4 s after an edit it is passed by; the last one heard is then taken.

## §5 After a scene
The mixer does not send what a scene changed. Everything is read again once it has settled.

## §6 Hanging up
Closing a socket with data unread resets it, and with meters on there always is some. The real mixer then took no call for about 25 seconds. So: meters off, our half closed, what still comes is read until the mixer closes its half (1 s at most), and only then close. It then answers the next call at once. A crash or a force-quit still leaves the 25 seconds.

## §7 When all of it comes again
For automation: what changes while the state is read again, or after a scene until then, was not moved by hand.
