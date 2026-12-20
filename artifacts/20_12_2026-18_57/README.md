# Starting garden threshold

The [site census](../20_12_2026-18_35/garden-sites.csv) lists candidate home towns in 30 worlds. The four-resident [control runs](../20_12_2026-18_35/garden-farms.csv) already use two bushes. For larger towns the probe retains the first two or all three cultivated bushes from the same natural start. It never credits their fruit to town stock. The two wild bushes are still available to the repeating order.

Each run lasts 360 turns, including winter, with one resident attending Farmer training and physically gathering and delivering berries. No greenhouse. `keep` disables municipal harvesting immediately; `bridge` uses Balanced through the first detected farm delivery, then switches to Keep orders. `TestDay` events are paired by town and turn. The probe checks money conservation every turn.

Files are named `population-bushes.csv`. The initial five- and six-resident samples use the first matching town per world. `extra` contains the remaining towns; `even` and `odd` split the remaining five-resident towns by alternating rows. Seven-resident files cover all matching towns. `bridge-recheck` covers only towns that went hungry with immediate Hold, not an independent sample.

`hungry` counts turns with shortage events. `min_food` is the minimum post-turn stock, including startup; `min_after_first_week` excludes turns 1–7. Compare these with five times the population for the tutorial reserve. Missing that reserve is distinct from missing meals. In particular, starting with 37 units and consuming six per turn leaves only 25 after two turns of training, regardless of bush count.

`probe.diff` records the isolated test harness changes. Build the modified test source against the normal game core. Pass the bush count and `keep` or `bridge` as arguments, and feed whitespace-separated seed and city pairs on stdin. The live game was not changed by this experiment.
