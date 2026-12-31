// THE RULES' SHARED DECLARATIONS, included inside a variant's namespace after its enums and its
// `A` (arena_decl.hpp, campaign_decl.hpp): every rule both variants hold by name, the rules one
// common file calls in another, and the GLUE each variant writes its own way (printing, effects,
// sides, the inventory, spawn points, teleporting), as its QC glue did. Includes nothing.
//
// ge:summary The rules' shared declarations, included in each variant's namespace (internal)
// ge:keywords rules-common glue declaration native-arena native-campaign
// ge:skill quakec shooter
// ge:test tests/shooters_edge_arena_rules_test.cpp

// THE RULES with a field's or the server's name.
#define SE_X(name, ...) void name(A& q);
SE_COMMON_FUNCTIONS(SE_X)
#undef SE_X

// THE RULES one file calls in another.
// common_util
void set_movedir(A& q);
void calc_move(A& q, Vec3 dest, float spd, int32_t done);
void use_targets(A& q);
void plat_rise(A& q);  // a plat at the bottom rises (common_map.cpp)
void effect_head(A& q, float kind);
void write_vec(A& q, Vec3 v);
void effect_explosion(A& q, Vec3 org);
void effect_beam(A& q, Vec3 from, Vec3 to);
float crandom(A& q);
float min_of(float a, float b);
float number_of(A& q, int32_t s);
int body_place(A& q, int32_t e);
// common_midair
bool midair_on(A& q);
void midair_read(A& q);
void midair_give(A& q);
void midair_fired(A& q, int32_t rocket);
// A blow on a player in midair: the damage the usual way deals on (through any armour when it
// is a counted hit's), or -1 when the mode has dealt with it.
float midair_blow(A& q, int32_t targ, int32_t inflictor, int32_t attacker, float amount);
// A player killed by another in midair: scored and told.
void midair_kill(A& q, int32_t targ, int32_t attacker, int32_t told, int32_t how);
// common_combat
void score_death(A& q, int32_t targ, int32_t attacker);
void damage(A& q, int32_t targ, int32_t inflictor, int32_t attacker, float points);
bool boxes_meet(A& q, int32_t a, int32_t b);
void telefrag(A& q, int32_t who);
void radius_damage(A& q, int32_t inflictor, int32_t attacker, float points, int32_t ignore,
                   int32_t how);
// common_weapons
int32_t weapon_word(A& q, float w, float i);
float weapon_number(A& q, float w, float i);
float weapon_rank(float w);
float ammo_for(A& q, float w);
void weapon_show(A& q);
void weapon_set(A& q, float w);
void weapon_select_best(A& q);
void weapon_impulse(A& q);
void weapon_frame(A& q);
void weapon_precache(A& q);
float weapon_of_rank(float rank);
int32_t weapon_missile(A& q, float w);
void ammo_spend(A& q, float w, float n);
// common_q2_arms: Quake II's weapons whole, when the arsenal's rows name them
bool q2_arsenal(A& q);
bool q2_weapon_frame(A& q);
float q2_hand_frame(A& q, float w);
bool q2_hand_asks(A& q, float w);
void q2_hand_drop(A& q);
void q2_weapon_precache(A& q);
bool q2_obituary(A& q, int32_t targ, int32_t attacker);
void q2_footsteps(A& q);
// The view axes set along `way` with the fractions of a degree dropped toward level and toward due
// east, as Quake II cuts an aim before it spreads a shot.
void q2_whole_vectors(A& q, Vec3 way);
// common_q3_arms: Quake III Arena's weapons whole, when the arsenal's rows name them
bool q3_weapon_frame(A& q);
void q3_weapon_precache(A& q);
bool q3_obituary(A& q, int32_t targ, int32_t attacker);
// common_flag: Quake II's grapple and techs (`sv_grapple`, `sv_techs`)
void flag_precache(A& q);
void flag_world_frame(A& q);  // the set of techs kept whole
void flag_before(A& q);       // before `self`'s move: the hook draws him in
void flag_after(A& q);        // after it: his tech's doing on himself
bool flag_obituary(A& q, int32_t targ, int32_t attacker);  // a kill by the hook, told
bool flag_soft_landing(A& q);  // no fall hurts `self` now
void flag_dies(A& q, int32_t p);
float flag_does(A& q, int32_t attacker, float points);       // his harm, as his tech makes it
float flag_lets_through(A& q, int32_t targ, float taken);  // what his tech leaves of a blow
// common_flame: the flamethrower, a slot whose row fires `flame`
bool flame_weapon_frame(A& q);
// A flame as it is thrown: its reach, how long it burns, its width at the end, the harm of a touch
// and what a body it has set alight loses each half second.
struct ThrownFlame {
  float reach = 0, life = 0, wide = 0, points = 0, burns = 0;
};
void throw_flame(A& q, Vec3 nozzle, Vec3 way, const ThrownFlame& t);
// common_items
void backpack_drop(A& q);
// A dead player's power (`kItQuad` or `kItInvisibility`) left where they died with the time it had
// left, for whoever touches it first; nothing with under a second left.
void power_drop(A& q, float bit);
void power_frame(A& q);
void item_precache(A& q);
// common_dmm4
void dmm4_give(A& q);
bool dmm4_shielded(A& q, int32_t p);
void dmm4_frame(A& q);
void dmm4_soaked(A& q, int32_t targ);
void dmm4_octa_taken(A& q);
void dmm4_octa_off(A& q);
void dmm4_pack_take(A& q);
void dmm4_precache(A& q);
// common_quake: Quake's own deathmatch rules, on while `quake_rules`.
bool quake_rules(A& q);
void quake_read(A& q);
void quake_act(A& q, float first, float last, bool hold, bool fire);
bool quake_acting(A& q);
void quake_fire_frames(A& q, float w, bool drawn);
void quake_pain(A& q);
void quake_die(A& q);
// A player blown below -40 by any rules: three pieces and his head, his body the head.
void gib_player(A& q);
void gib_precache(A& q);
void body_death_frames(A& q, bool drawn);
void body_pain_frames(A& q);
void quake_dead_frame(A& q);
void quake_corpses_make(A& q);
void quake_corpse(A& q);
void quake_blast_bodies(A& q, int32_t inflictor, float points);
void quake_land(A& q);
int32_t quake_spawn_spot(A& q);
void quake_flash(A& q, Vec3 at);
void quake_kill(A& q);
// The seconds until an item of `kind` comes back in the mode played, or -1 for never.
float quake_respawn(A& q, float kind);
// The item `self`'s respawn time by its kind, `keep` for one of no kind (-1: never).
float quake_item_respawn(A& q, float keep);
int32_t quake_key_name(A& q, float key);
void quake_key_start(A& q, float key);
void quake_change_parms(A& q);
bool quake_carried_kit(A& q);
bool quake_weapons_stay(A& q);
// Whether the splash from `inflictor` reaches `targ` past the walls.
bool quake_sees(A& q, int32_t inflictor, int32_t targ);
float quake_best_weapon(A& q);
// Whether a weapon picked up (`pack` from a backpack) goes into the hand.
bool quake_takes_in_hand(A& q, float w, bool pack);
void quake_power_frame(A& q);
void quake_quad_heard(A& q);
void quake_precache(A& q);
// common_player
void player_pain(A& q);
void player_die(A& q);
void jump_sound(A& q);
void swim_sound(A& q);
void player_precache(A& q);

// THE HELPERS the campaign's own rules call too.
void brush_start(A& q);
void trigger_start(A& q);
void trigger_fire(A& q);
void fire_pellets_from(A& q, Vec3 from, float pellets, float points, float spread, float reach,
                       float w = 0);
void fire_pellets_far(A& q, float pellets, float points, float spread, float reach, float w = 0);
void fire_pellets(A& q, float pellets, float points, float spread);
int32_t launch_from(A& q, Vec3 from, int32_t mdl, float mtype, float spd, float life);
int32_t launch(A& q, int32_t mdl, float mtype, float spd, float life);

// THE GLUE, each variant's own.
void say_all(A& q, float level, std::initializer_list<int32_t> text);
void say_to(A& q, int32_t to, float level, std::initializer_list<int32_t> text);
int32_t name_of(A& q, int32_t class_name, int32_t fallback);
void effect_send(A& q, Vec3 org, float set);
void effect_impact(A& q, Vec3 org, float count, float bleeds);
bool team_shoves(A& q, int32_t a, int32_t b);
bool same_team(A& q, int32_t a, int32_t b);
int32_t game_words(A& q, int32_t key, int32_t a, int32_t b, int32_t c, int32_t d);
bool pellets_as_one_blow();
bool game_quiet(A& q);
int32_t death_words(A& q, int32_t targ, int32_t attacker);
void drop_on_death(A& q);
bool items_come_back(A& q);
bool weapon_may_take(A& q, bool held);
bool weapon_stays(A& q);
bool plat_waits(A& q);
void player_jump(A& q);
int32_t spawn_point(A& q);
void give_inventory(A& q);
void player_respawn(A& q);
bool teleport_takes(A& q, int32_t who);
bool teleport_flashes(A& q);  // a flash at each end, one of the five sounds, and the hum
void teleport_arrived(A& q, int32_t who);
void note_frag(A& q, int32_t killer, int32_t killed);
void missile_now(A& q, int32_t m);
