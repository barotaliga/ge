# cvar-lift-classic-settings: audit

Our files are on branch claude/project-thread-2j54np, as changed against main. Only what that branch adds or changes was judged; units that were already on main are outside this audit.
The similarity compare against the reference read for the answers flags these new units:
- the settings-registration functions, on names (setting names and the player-visible help and values texts, which crossed as (seen)),
- three file-scope comment blocks, on comments (trailing comments that name a setting beside its field),
- one header, on struct.
Each was read by hand. The verdicts are below. (read)

## 1
engine/console/chat_shape.hpp: no resemblance (read)
Our split into one struct of settings, one struct of facts and one shaped-line result, with the pieces exposed apart, is our own. The comment block describes the behaviour in our words. (read)

## 2
engine/console/chat_shape.cpp: no resemblance (read)
The filter, the name test and the stamp are three functions of our own, and the stamp is built another way. The order of the steps follows the answers' behaviour, not the reference's code. The registration's shared words are setting names and player-visible texts only. (read)

## 3
engine/console/chat_ignore.hpp: no resemblance (read)

## 4
engine/console/chat_ignore.cpp: no resemblance (read)
The added kind test is the plain form of the answered behaviour, over the engine's own line kinds. The new registration function shares only the setting's name and its player-visible texts. (read)

## 5
engine/console/view.hpp: no resemblance (read)

## 6
engine/console/view.cpp: no resemblance (read)
The two settings are bound in the existing constructor under the engine's own names, with a default the reference does not have. (read)

## 7
engine/hud/chat_hud.hpp: no resemblance (read)
The tool's comment and struct match is a three-field settings struct whose fields carry trailing comments naming each setting. That is a player-visible name and this tree's convention for every settings struct. The field names, the order of the two functions and the comment block are our own. (read)

## 8
engine/hud/chat_hud.cpp: no resemblance (read)
The fade and the colour are two small functions of our own. The green's numbers come from the answers. (read)

## 9
engine/platform/window_cvars.hpp: resembles (read), names
The function this header declares to say whether the two-ear mix is on (the last declaration in the added block, after the mouse test) has the same name as the reference's function for the same test. The struct fields and the comment block do not resemble it. (read)
Suggested fix: rename it in our own words, for example `two_ears_on`. (derived)

## 10
engine/platform/window_cvars.cpp: resembles (read), names
The same two-ear test, defined last in the added code, right after the mouse test. The four registrations share only setting names and player-visible texts, and one function binding all four is not the reference's split. (read)

## 11
engine/replay/viewer_face.hpp: no resemblance (read)

## 12
engine/replay/viewer_words.hpp: no resemblance (read)

## 13
engine/replay/viewer_words.cpp: no resemblance (read)

## 14
engine/server/console_log.hpp: resembles (read), names
The function this header declares to register the window's four log settings has the same name as the reference's function that registers the same four settings. The new settings struct's field names follow the engine's own existing log struct on main, so they are not counted. (read)
Suggested fix: rename it in our words, for example `add_window_log_settings`. (derived)

## 15
engine/server/console_log.cpp: resembles (read), names
The same registering function, defined first in the added code. Its body shares only the setting names, defaults and player-visible texts. The added line-by-line writer is our own. (read)

Count: 4 files resemble, all on names, from two function names: the two-ear test (engine/platform/window_cvars.hpp and .cpp) and the window log's registering function (engine/server/console_log.hpp and .cpp). Renaming those two functions in our own words clears all four. No file resembles on structure, order of constants or comments. (read)
