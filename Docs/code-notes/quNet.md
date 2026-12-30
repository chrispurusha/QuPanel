# quNet, quFiles

## §1 Two kinds of socket
Winsock and BSD sockets differ in types, errors, how to make one non-blocking and what to poll. `quNet.c` holds all of it, so the link and the search are the same code everywhere.

## §2 Waking the link's thread
A socket pair on Windows, where a pipe cannot be polled; a pipe elsewhere.

## §3 File names on Windows
The narrow calls use the PC's old code page, so a name with an accent would not be found. `quFiles.c` turns UTF-8 into wide names. Settings files have plain line ends on every system, and either kind is read.
