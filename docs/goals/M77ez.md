Status: done
Milestone: **Quake's sky in the 3D-card look bends as the original's does**
Exit: e1m2-4, e1m5-6 and e1m7-5 hold over 99% within 16 levels (`original_tour.sh --game=q1`)
Labs: `se-map-tour`

Found by M77de's tour, 2026-12-23. The 3D-card look placed the clouds at every pixel where the
original places them at the corners of pieces of the sky's faces and slides between them. A sky is
now cut on the grid its liquids are cut on (128 units, `TextureSource::warp_grid`) and that look reads
the clouds' texel from the corners. The software look finds it every 32 pixels along a face's run and
steps between, through a pixel's corner (`soft_sky` in `kits/brush/app/bsp.wgsl`).

| View, `vid_ref gl` | Within 4 levels, now | Within 16, now |
| --- | --- | --- |
| e1m2-4 | 99.8% | 100% |
| e1m5-6 | 99.9% | 100% |
| e1m7-5 (97.3% within 16 before) | 99.6% | 100% |

e1m7-5 in the software look: 99.85% within 4, 99.99% within 16 (99.5% before).
