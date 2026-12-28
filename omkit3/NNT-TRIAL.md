# The bird network on the camera's own engine: first trial (2026-12-28)

This card does **not** find birds: the network's weights are random numbers. It asks two questions only the camera can answer.
Does the OM-5 Mark II's image engine give exactly the numbers the computer worked out, and how long does a pass take?
Card files only, nothing to flash. Not camera-tested.

## Before you start
- Keep your present card's `OMKIT` folder: copy it off. Going back is copying it back.
- After a copy over USB: lever off, wait 10 seconds, lever on, twice.
- Use a charged battery.

## Steps
1. Switch the camera on, in P, with the lens cap off. Leave it alone for **1 minute**, with the live picture on the screen. The
   test starts 20 seconds after power-on and takes about 20 seconds. Nothing shows on the screen. A short stutter of the live
   picture is possible. Did you see one, or anything else unusual?
2. Take one photo. Is it saved, and does it look normal?
3. Switch off, wait 10 seconds, switch on, and leave it alone for 1 minute again.
4. Send `OMKIT/LOG/CORE.LOG`.

Stop at a restart, a freeze or a black screen that stays, and send the log. Take the battery out if the camera does not react.

## What the log says
Lines with `CADNNT`, one summary for each of three networks, for example
`NN3: ALL RIGHT: 20 of 20 runs right; engine time 16100 to 16900 us, 16400 on average` (numbers made up).

- **All right:** the engine works as the emulator does, and the time is real. The estimate for NN3, from an E-M5 Mark III, is 16.3 ms.
- **WRONG:** the line before names the first map that differs. NN1 and NN2 then show whether narrow or wide maps are at fault.
- **past the firmware's deadline** or **no answer:** the program hung or is too slow. The test stops there by itself.
