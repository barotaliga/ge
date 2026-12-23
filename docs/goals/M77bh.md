Status: done
Milestone: **Return to Castle Wolfenstein's programs each put their own packs first**: a file both programs have is read from the pack of the one that plays
Exit: `load_order_of` (`games/shooters_edge/classic/content/load_order.cpp`) gives the campaign `sp_` and the matches `mp_` as `vfs::GameLayout::top_prefixes`, beside the other program's packs left out
Labs: none (`tests/classic_content_profile_test.cpp`)

**Built (2026-12-22).** On the retail packs, 82 files a match reads had come from the shared pack
in place of its own, `default.cfg` and `scripts/common.shader` among them.

Next: none.
