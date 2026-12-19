# Time Looper's reverbs

Copied unchanged from `peculiar-instruments/time-looper` at `8f2822f` (AGPL, as here):
`source/capsules/time-looper/` TickMath.h, ReverbSlot.h and reverbs/. Any capsule can use them:
`timelooper::ReverbSlotOf<timelooper::DattorroReverb>` is the Dattorro with its types, pre-delay,
early reflections, spring and shimmer. They are tuned for 62,500 ticks a second whatever the host
rate, so call `tick` that often (`../rumination-lab/sound/Reverb.h` shows how).

Keep them identical to Time Looper's: a fix goes there first, then here.
