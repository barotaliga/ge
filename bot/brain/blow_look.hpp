// A hit from someone he does not see turns him to it (`blowlook`): the way the blow came from, as
// the client is told it, is looked down for a moment, and whoever stands there is then seen by the
// senses as anyone in view is. Before it a zombie a few steps behind him threw at his back until
// he fell: only a player's blow, and only one from afar, was taken in (ears.hpp).
//
// ge:summary Turning to the way a hit came from when nobody is in view (`blowlook`)
// ge:keywords blow-look blowlook turn-to-hit hurt damage-direction behind back monster campaign
// ge:skill shooterbots bots
// ge:test tests/shooterbots_blow_look_test.cpp
#pragma once

#include "bot/brain/bot_view.hpp"
#include "bot/brain/fighter.hpp"

namespace ge::shooterbots {

// A blow from `from` on a player at `self` looking down `yaw`: whether it has a bearing worth
// turning to (`at`, the spot to look at): not one from under or over him (a blast at his feet),
// nor one from what he looks at already.
bool blow_bearing(ge::shooter::Vec3f self, float yaw, ge::shooter::Vec3f from,
                  ge::shooter::Vec3f& at);

// Takes in this command's hits (`Fighter::hurt_from`), before the ears clear them.
void blow_note(Fighter& f, const BotView& s, int me, double t);

// Sets the look down the last blow's way while its moment lasts and he has no aim in hand; else at
// the monster he keeps his eyes on (`Fighter::eyes_on`) while it stands in the open: one that
// throws and that nothing of his hurts is no target, and its throws came at him out of his view.
void blow_look(Fighter& f, const BotView& s, int me, double t);

}  // namespace ge::shooterbots
