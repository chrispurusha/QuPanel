# quStore

## §1 The file
Text: `QuPanel settings 1`, then `mixer` model major minor, and for each channel `name`, `mute` and a `set` channel id index value for each setting heard; the numbers of the protocol, in hex but for the value. The last line is `end`: without it the file was cut short and is refused, as is any line not understood. It is written beside its place and moved there once whole.

Everything heard is kept, also what cannot be sent back today (§3).

## §2 The order of a restore
Mutes that go on first, then 48V, preamps and sources, processing, groups and names, levels, and last the mutes that come off: so nothing is heard before it is as it should be.

## §3 What is beyond it
The state holds settings `qu_may_edit()` lets nobody send: the FX units' own, a group's mode, and two numbers not in the document. They are counted when they differ, never sent.

## §4 A file from another model
Only channels both mixers have are compared or put back. Without that, a channel the file has never heard of would lose its name and its mute. The window says which model the file is from.
