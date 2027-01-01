# The bird detector froze and restarted the camera (31 December 2026)

Card `caduceus3-0083-210bfdbb-next-alpha.zip`, the owner's test and CORE.LOG. The first camera run of our own image engine programs.

**What the log shows.** After Birds was chosen, every start began with the network's self-check, before any Live View picture was read.
In five starts it ended with `the engine's outcome 2, result a111`: the firmware's 100 ms deadline and reset of the engine slot, three times in a
row. In others the camera restarted within about a second. The application then stood in state 5101, half-press was dead and the lever
could not switch off. The rescue restarted it twice, 27 s and 14.5 s after the lever went off. The choice was stored, so each start tried again.

**Cause (inferred, not confirmed on a camera).** The stream unit's wait (X1 head 0x1d) has a register field, bits 115-119. Ours named the idle
register 31 in all 22 waits (BIRD 11, FRONT 11). In OMKit's programs, which run on this camera, all 118 name the register handed last. In the
firmware's own 408 of 474 do; the others name another live register, and the four with 31 come after code that wrote it. nsud-dev's public notes
report waits failing on an E-M5 III with a wrong register there. If the wait returns early, the program jumps through a list that has not
arrived. fenykl's emulator ignores the field, so every check on the computer passed. The other fields compared showed no difference.

**Change.** D274 (the register, and a list that ends the job if it is read too early) and D275 (one failure stops it; `TRIAL.TXT`).

**Checked on the computer.** `encoding_check.py`: the old files wrong, the new ones right. `front_check.py` 5 of 5 and `detector_check.py` 7 of 7
exact in fenykl's emulator. Not shown: that the `EARLY` end works, since fenykl stops at the first unknown register when a wait does not wait.

**Second camera run (card `ec0cca24`, the owner, 31 December 18:27 to 18:30): the same deadline, so the wait register was not (all of) the cause.**
Three runs of the network, one a start, each `outcome 2, result a111` after about 124 ms. After the first the camera worked on for 100 s and nothing was
detected, as D275 has it. The next start had Birds at Off (`the run before ended while BIRD was tried: off now`). It was chosen again by hand 14.6 s
after power-on, and once more 7.5 s after the restart; the camera went down within about 0.3 s of each deadline. The log's last start has Birds at Off and ends at 4.3 s without a fault in it.
The stop and `TRIAL.TXT` did what they should; choosing Birds again met the same fault.

**What was found then.** A comparison of every register field with the 34 known programs (41,614 words): only ours read an address through register 31
of A, B or G (D276). It is not known whether the hardware has them: fenykl's emulator does, and the firmware writes some of them. The next card asks (D277).

**Third camera run (card `78bb1ab8`, the owner, 31 December 18:57 to 18:59): no freeze, no restart, no deadline, and no detection.** In both starts with Birds chosen all
seven questions of `PROBE.DSP` were right, 11 to 19 us each. So register 31 is not the cause (B31, G31 and A31 read back right), and transfers, the wait, lane loads and stores and
the rare lane operations work in Live View. Then the network ended with `EARLY` about 0.3 s after it was asked: its list was not in local memory after the first wait. No picture was looked at.
Two differences from the transfer that worked: three registers set in the same words as lane operations (`li` to B beside S3 head 0x1e, or beside head 6, is in none of the 34 known programs), and the address worked out
between the first two values handed (the firmware does that too). The place in local memory differs as well (0x1400, not 0x800), and the source is the start of the network's memory. D278 removes the first two and asks about each.

**Fourth camera run (card `9c5a2235`, 18:32 to 18:33): eight questions right, the ninth (`chunk`) all zeros, in the old and the new form, twice. This explains every run before it.** `chunk` and the
network share one thing that no other question has: an address in B0. The hand and the wait (X1 heads 0x1c, 0x1d) name B0 in their other register field, and all 34 known programs put 1 there in their very first word and never
use it for anything else (one writes it once more, in a loop). So B0's value selects the stream engine, and with another value both do nothing. Ours never set it, and the first cards' loops overwrote it (D279). With that rule in the
emulator each of the four cards fails there as it did on the camera. Earlier comparisons looked at the words that hand values, not at what the register they name holds.

**Fifth camera run (card `20008dbd`, 18:51): it works.** All nine questions right, `chunk` among them; the network's checksum over its test picture is the one the computer gives (98f0fb8b), so the whole network computes on the camera
what it computes in the emulator. Measured: 18.5 to 18.9 ms for the network and 1.6 ms for the picture before it (estimates 16.3 and 2.5), about 23 passes a second, none failed in the complete lines of the log; the owner saw frames on birds.
How well it finds them is the model's matter and still to be improved. The debug build's snapshot "application stuck" at 46.8 s came after 8 s in one state with a key held; the camera went on as before.

**Side effect seen.** Two starts that ended while the effects' programs were being read made core turn "effects in RAW" off.
A new core or a changed file tries it again.

**Not looked into.** CADFIND's periodic call took 0.3 to 1.9 s at start, probably its icon pictures.

**Sequel, 1 January 2027 (card `b183a23e`, 27 starts, 55 photos): one request given up, no freeze.** At 96.2 s of the start of 15:24, during a series of photos, `request 2779 on slot 0: no answer in 200 ms, pending`:
outcome 4, all result words zero, so no answer yet; not outcome 2, the deadline. The engine task (`0x6032d0ca`) takes one job at a time from the slot's queue and starts that job's own time limit then; the limits, by job number from 0, are
20, 13, 2000, 2000, 2000, 1000, 1000, 1000, 8, 4000, 4, 600, 18, 100 (ours), 2000, 500, 3500, 500 and 30 ms. So 200 ms from the post can pass in the queue. Which job was ahead is not in the log. D350, D351.
