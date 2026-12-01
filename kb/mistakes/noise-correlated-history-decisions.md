---
type: Mistake
title: Temporal decisions that depend on the sample they weight bias the result
description: In OSC-GI, resetting a cache entry's history, lengthening it, or guiding rays by values that include the current or recent noisy samples made dark entries drift 15 to 36% bright or dip 14% dark.
tags: [mistake, denoising, temporal, osc-gi, bias]
status: stable
generated: { by: claude_code/claude-opus-5-5, at: 2026-12-01T00:00:00Z }
---

# What happened

While denoising OSC-GI (D18), four temporal controls each biased the
image in dark, heavy-tailed areas (a dark room lit by a small sun patch,
where most updates miss the patch and a few hit it):

1. **Reset on the current sample.** A change test on this update's value
   reset the history when the value was far from it. Bright outliers
   could trigger it, dark ones could not (they are bounded by zero), and
   the triggering outlier then got a blend weight of 1/2: +34%.
2. **History length from the entry's noise.** A bright outlier raised the
   entry's variance estimate, the longer history then kept that outlier
   longer: +36% over 900 frames.
3. **Guided rays while values are replaced.** Directions were picked in
   proportion to their stored value while reset entries replaced values
   update after update: bright draws were re-rolled, dark draws stayed;
   the image dipped 14% too dark after a light change.
4. **Repeated rescaling by a noisy ratio** compounds downward (Jensen).

# Why

Each control was correct for noise-free values. With noise, a decision
that is correlated with the sample it weights selects samples, and the
selection is asymmetric when the distribution has a heavy right tail.

# Rule

- Decide resets and weights from signals independent of the sample being
  weighted: earlier updates' moments, the previous update's value, or
  noise-free signals (shadow rays, which inputs changed).
- Keep history lengths fixed, not driven by the estimated noise.
- Guide sampling only where values are averaged, not where they are
  replaced.
- Check long runs (600 to 900 frames) and light changes, not only
  32-frame means: these biases build up over hundreds of frames.
