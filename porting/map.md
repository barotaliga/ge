# Porting map

A WORKING DOCUMENT (`porting/` is deleted when porting ends). One row per engine file that was
ported: the reference module it reproduces and the reference identifiers it covers, so a search
for a reference name (`make find Q=generateLevel`) lands on the engine file. The engine's own
files never name their reference; this table is the only place the link is kept.

`make agents-check` holds this table: every engine file named exists, rows are sorted by path,
and no engine file appears twice. Add a row in the same PR that adds a ported file, and move
the row when the file moves.

| Engine file | Reference module | Reference identifiers |
| --- | --- | --- |
| `engine/audio/dsp.cpp` | `oss-game-framework/src/audio/synth.ts` | fillNoise shaperCurve |
| `engine/audio/dsp.hpp` | `oss-game-framework/src/audio/synth.ts` | NOISE_POOL_S SHAPER_STEPS |
| `engine/audio/rack.cpp` | `oss-game-framework/src/audio/rack.ts` | createRack |
| `engine/audio/rack.hpp` | `oss-game-framework/src/audio/rack.ts` | Rack createRack |
| `engine/audio/sound.cpp` | `oss-game-framework/src/audio/play.ts` | playDef playSound shaped |
| `engine/audio/sound.hpp` | `oss-game-framework/src/audio/types.ts`, `play.ts` | SoundVoice SoundDef SoundBank PlayShape playDef playSound |
| `engine/audio/synth.cpp` | `oss-game-framework/src/audio/synth.ts` | createSynth envelope steer layer tone noise |
| `engine/audio/synth.hpp` | `oss-game-framework/src/audio/synth.ts`, `view.ts` | createSynth EchoOptions SynthOptions scaledView LIMITER_THRESHOLD_DB |
| `engine/audio/voice.hpp` | `oss-game-framework/src/audio/voice.ts` | ToneOptions NoiseOptions LayerSpec LayerTarget MIN_ATTACK_MS MAX_CUTOFF_RATIO safeCutoff shaperSteepness shaperPush envelopeShape |
| `engine/core/heightfield.hpp` | `oss-game-framework/src/core/heightfield.ts` | createHeightfield fillField sampleField sampleFieldGradient fieldGradient fieldCell |
| `engine/core/math.hpp` | `oss-game-framework/src/core/math.ts` | angleDiff |
| `engine/core/noise.hpp` | `oss-game-framework/src/core/noise.ts` | valueNoise noiseField sampleNoise |
| `engine/core/num.hpp` | JavaScript number semantics | Math.round Math.imul Math.max Math.min Math.sign `\|0` `>>>0` `%` |
| `engine/core/num_text.cpp` | JavaScript `Number.prototype` | toFixed toString |
| `engine/core/num_text.hpp` | JavaScript `Number.prototype` | toFixed toString |
| `engine/core/output.cpp` | `oss-game-framework/src/core/output.ts` |  |
| `engine/core/output.hpp` | `oss-game-framework/src/core/output.ts` | recentLogs setOutputSink |
| `engine/core/prng.hpp` | `oss-game-framework/src/core/prng.ts` | pickIndex createRng |
| `engine/core/quat.hpp` | `oss-game-framework/src/core/quat.ts` | fromEuler toEuler fromAxisAngle |
| `engine/core/solar.cpp` | `oss-game-framework/src/core/solar.ts` |  |
| `engine/core/solar.hpp` | `oss-game-framework/src/core/solar.ts` | sunAt moonAt daylightWindow sunOnDate hourOfElevation |
| `engine/loop/run_clock.hpp` | `oss-game-framework/src/loop/run-clock.ts` | createRunClock MAX_FRAME_SECONDS |
| `games/fall_line/kits/helicopter/heli.cpp` | `game5/engine/game/heli.ts`, `heli-rotor.ts` | stepHeli crashHeli heliDown heliWithin freshHeli thrustMost inducedFlow |
| `games/fall_line/kits/helicopter/heli.hpp` | `game5/engine/game/heli-state.ts`, `heli.ts` | HeliState HeliControls heliQuat discQuat heliPoint heliMass |
| `games/fall_line/kits/helicopter/pilot.cpp` | `game5/engine/game/heli-pilot.ts` | pilotControls pilotInput |
| `games/fall_line/kits/helicopter/pilot.hpp` | `game5/engine/game/heli-pilot.ts` | pilotControls HeliAim |
| `games/fall_line/kits/helicopter/spec.hpp` | `game5/engine/game/defs/heli.ts` | HELI |
| `games/fall_line/kits/helicopter/wash.cpp` | `game5/engine/game/heli-wash.ts` | washAt inducedOf |
| `games/fall_line/kits/helicopter/wash.hpp` | `game5/engine/game/heli-wash.ts` | washAt |
| `games/fall_line/kits/mountain/analysis/cliffs.cpp` | `game5/engine/analysis/cliffs.ts` | checkCliffs checkDrops |
| `games/fall_line/kits/mountain/analysis/cliffs.hpp` | `game5/engine/analysis/cliffs.ts` | checkCliffs checkDrops |
| `games/fall_line/kits/mountain/analysis/course.cpp` | `game5/engine/analysis/index.ts` | analyzeLevel (a resort's course, `network: false`; the engine's own checks) |
| `games/fall_line/kits/mountain/analysis/cross_course.cpp` | `game5/engine/mapgen/ski-cross.ts` | the course's rule (R35) as its own analysis; the reference has no ski-cross assertions |
| `games/fall_line/kits/mountain/analysis/crossings.cpp` | `game5/engine/analysis/crossings.ts` | selfCrossings |
| `games/fall_line/kits/mountain/analysis/crossings.hpp` | `game5/engine/analysis/crossings.ts` | selfCrossings |
| `games/fall_line/kits/mountain/analysis/index.cpp` | `game5/engine/analysis/index.ts` | analyzeLevel |
| `games/fall_line/kits/mountain/analysis/index.hpp` | `game5/engine/analysis/index.ts` | analyzeLevel |
| `games/fall_line/kits/mountain/analysis/park.cpp` | `game5/engine/analysis/trick-field.ts` | checkTrickField (the park's count, built shape, landing drop, pitch, lead, gaps, gates and run-in) |
| `games/fall_line/kits/mountain/analysis/race.cpp` | `game5/tests/slalom_test.ts` | the slalom course's assertions, as R31's analysis |
| `games/fall_line/kits/mountain/analysis/race.hpp` | `game5/engine/mapgen/race-course.ts` | raceCourseOf |
| `games/fall_line/kits/mountain/analysis/race_checks.hpp` | `game5/tests/downhill_test.ts` | the course checks the speed events share with the slalom |
| `games/fall_line/kits/mountain/analysis/resort.cpp` | `game5/engine/analysis/resort.ts` | analyzeResort (the engine's own subset of its checks) |
| `games/fall_line/kits/mountain/analysis/resort.hpp` | `game5/engine/analysis/resort.ts` | analyzeResort |
| `games/fall_line/kits/mountain/analysis/routes.cpp` | `game5/engine/mapgen/ski-routes.ts` | the R42 judging, re-held on the published routes (the reference has no route analysis) |
| `games/fall_line/kits/mountain/analysis/routes.hpp` | `game5/engine/mapgen/ski-routes.ts` | judge |
| `games/fall_line/kits/mountain/analysis/shared.cpp` | `game5/engine/analysis/index.ts` | analyzeLevel (R13, R15, R19) |
| `games/fall_line/kits/mountain/analysis/shared.hpp` | `game5/engine/analysis/index.ts` | analyzeLevel (R13, R15, R19) |
| `games/fall_line/kits/mountain/analysis/speed_race.cpp` | `game5/tests/downhill_test.ts` | the downhill, super-G and giant slalom assertions (also super_g_test.ts, giant_slalom_test.ts), as R32, R33 and R36's analysis |
| `games/fall_line/kits/mountain/analysis/speed_track.cpp` | `game5/tests/speed_ski_test.ts` | the speed track's assertions, as R34's analysis |
| `games/fall_line/kits/mountain/labs/dem_tiles.cpp` | `game5/scripts/lib/dem-tiles.mjs` | openTiff createDem tileName fetchTile heightAt |
| `games/fall_line/kits/mountain/labs/dem_tiles.hpp` | `game5/scripts/lib/dem-tiles.mjs` | createDem tileName fetchTile heightAt |
| `games/fall_line/kits/mountain/labs/fetch.cpp` | `game5/scripts/real-hints.mjs`, `game5/scripts/real-faces.mjs` | a download to a file through curl |
| `games/fall_line/kits/mountain/labs/junctions_lab.cpp` | `game5/scripts/junctions-lab.mjs` | the steps by kind, the sheet (read down each run's line, not every packed cell) |
| `games/fall_line/kits/mountain/labs/osm_data.cpp` | `game5/scripts/real-hints.mjs` | the map API's tiles and relations, read and cached (the XML read by the lab's own scanner) |
| `games/fall_line/kits/mountain/labs/park_lab.cpp` | `game5/scripts/level-map.mjs` | the park drawn (the close-up and the detrended profile are the engine's own) |
| `games/fall_line/kits/mountain/labs/real_faces_lab.cpp` | `game5/scripts/real-faces.mjs`, `game5/scripts/lib/real-face-files.mjs` | crop smooth encode measure writeFaceFile writeFaceIndex (the crop search not carried) |
| `games/fall_line/kits/mountain/labs/real_hints_lab.cpp` | `game5/scripts/real-hints.mjs`, `game5/scripts/lib/real-face-forest.mjs`, `game5/scripts/lib/real-face-files.mjs` | fetch parse lifts pistes woods encode writeHintFile writeHintIndex (houses, streets, the town and water not carried) |
| `games/fall_line/kits/mountain/labs/real_maps_lab.cpp` | `game5/scripts/resort-map.mjs`, `game5/tests/real_faces_test.ts` | every face built on a seed: the attempt, the build time, what it carries |
| `games/fall_line/kits/mountain/labs/resort_lab.cpp` | `game5/scripts/resort-map.mjs` | the plan, the listing (no panorama or charts yet) |
| `games/fall_line/kits/mountain/labs/resort_map.cpp` | `game5/scripts/lib/resort-draw.mjs` | renderResortPlan |
| `games/fall_line/kits/mountain/labs/resort_map.hpp` | `game5/scripts/lib/resort-draw.mjs` | renderResortPlan |
| `games/fall_line/kits/mountain/labs/routes_lab.cpp` | `game5/scripts/level-map.mjs` | the routes drawn (the close-up and the side view are the engine's own) |
| `games/fall_line/kits/mountain/labs/ski_cross_lab.cpp` | `game5/scripts/level-map.mjs` | the course drawn (the close-up and the detrended profile are the engine's own) |
| `games/fall_line/kits/mountain/labs/skijump_hills_lab.cpp` | `game5/scripts/skijump-hills-lab.mjs` | measure (tower raised dig fill cut rms arena drop); the pictures are the engine's own |
| `games/fall_line/kits/mountain/labs/slalom_lab.cpp` | `game5/scripts/level-map.mjs` | the course drawn (the straightened panel is the engine's own) |
| `games/fall_line/kits/mountain/labs/speed_events_lab.cpp` | `game5/scripts/level-map.mjs` | the course drawn (the straightened panel is the engine's own) |
| `games/fall_line/kits/mountain/labs/speed_ski_lab.cpp` | `game5/scripts/level-map.mjs` | the track drawn (the side profile is the engine's own) |
| `games/fall_line/kits/mountain/lifts/lift_loop.cpp` | `game5/engine/game/lift-line.ts`, `lift-loop.ts` | liftPlans carrierAt carrierSpeedAt carrierClock carrierLoop carrierCount carrierPlace loadAt offAt inLoadZone boardAt nextCarrierIn |
| `games/fall_line/kits/mountain/lifts/lift_loop.hpp` | `game5/engine/game/lift-line.ts`, `lift-loop.ts` | LIFT_LOOK LiftPlan carrierAt carrierPlace inLoadZone |
| `games/fall_line/kits/mountain/mapgen/access_build.cpp` | `game5/engine/mapgen/access-build.ts` |  |
| `games/fall_line/kits/mountain/mapgen/access_build.hpp` | `game5/engine/mapgen/access-build.ts` |  |
| `games/fall_line/kits/mountain/mapgen/berm.hpp` | `game5/engine/mapgen/berm.ts` | bermProfile bermCrest |
| `games/fall_line/kits/mountain/mapgen/cliffs.cpp` | `game5/engine/mapgen/cliffs.ts` | layCliffs stampCliff |
| `games/fall_line/kits/mountain/mapgen/cliffs.hpp` | `game5/engine/mapgen/cliffs.ts` | cliffProfile cliffFootprint onCliff layCliffs stampCliff |
| `games/fall_line/kits/mountain/mapgen/course_day.cpp` | `game5/engine/mapgen/course-day.ts` | courseDay DAY_SALT |
| `games/fall_line/kits/mountain/mapgen/course_day.hpp` | `game5/engine/mapgen/course-day.ts` | courseDay |
| `games/fall_line/kits/mountain/mapgen/course_gates.cpp` | `game5/engine/mapgen/course-gates.ts` | courseGates hashPick chooseCourse |
| `games/fall_line/kits/mountain/mapgen/course_gates.hpp` | `game5/engine/mapgen/course-gates.ts` | courseGates hashPick chooseCourse |
| `games/fall_line/kits/mountain/mapgen/course_prep.cpp` | `game5/engine/mapgen/course-prep.ts` | prepareCourse startDrop combStretch groomStretch shaveCrests clearedTrees |
| `games/fall_line/kits/mountain/mapgen/course_prep.hpp` | `game5/engine/mapgen/course-prep.ts` | Stretch CoursePrep prepareCourse clearedTrees |
| `games/fall_line/kits/mountain/mapgen/courses.cpp` | `game5/engine/mapgen/courses.ts` | composeCourse courseArc runAt nearestOn |
| `games/fall_line/kits/mountain/mapgen/courses.hpp` | `game5/engine/mapgen/courses.ts` | Piece CoursePlan composeCourse courseArc |
| `games/fall_line/kits/mountain/mapgen/digest.cpp` | `game5/engine/mapgen/digest.ts` | levelDigest |
| `games/fall_line/kits/mountain/mapgen/digest.hpp` | `game5/engine/mapgen/digest.ts` | levelDigest |
| `games/fall_line/kits/mountain/mapgen/discipline_rules.hpp` | `game5/engine/mapgen/discipline-rules.ts` | DISCIPLINE_RULES.slalom .downhill .superG .giantSlalom .speedSki |
| `games/fall_line/kits/mountain/mapgen/drags.cpp` | `game5/engine/mapgen/drags.ts` |  |
| `games/fall_line/kits/mountain/mapgen/drags.hpp` | `game5/engine/mapgen/drags.ts` |  |
| `games/fall_line/kits/mountain/mapgen/drift.cpp` | `game5/engine/mapgen/drift.ts` | dealDrifts stampDrifts trimDrifts |
| `games/fall_line/kits/mountain/mapgen/drift.hpp` | `game5/engine/mapgen/drift.ts` | dealDrifts driftAt stampDrifts trimDrifts |
| `games/fall_line/kits/mountain/mapgen/drops.cpp` | `game5/engine/mapgen/drops.ts` | layDrops publishDrops |
| `games/fall_line/kits/mountain/mapgen/drops.hpp` | `game5/engine/mapgen/drops.ts` | layDrops publishDrops |
| `games/fall_line/kits/mountain/mapgen/forest.cpp` | `game5/engine/mapgen/forest.ts` | growForest (and its resort options) |
| `games/fall_line/kits/mountain/mapgen/forest.hpp` | `game5/engine/mapgen/forest.ts` | growForest treeAge trunkRadius ForestOptions |
| `games/fall_line/kits/mountain/mapgen/generate.cpp` | `game5/engine/mapgen/generate.ts` | attemptLevel searchLevel compileLevel normalAt generateResortLevel |
| `games/fall_line/kits/mountain/mapgen/generate.hpp` | `game5/engine/mapgen/generate.ts` | generateLevel subSeed compileLevel |
| `games/fall_line/kits/mountain/mapgen/grades.cpp` | `game5/engine/mapgen/grades.ts` | GRADES UNGRADED steepestSpan dealGrade GRADE_SALT |
| `games/fall_line/kits/mountain/mapgen/grades.hpp` | `game5/engine/mapgen/grades.ts` | GRADES UNGRADED gradeRow pisteGradeOf steepestSpan verticalBand |
| `games/fall_line/kits/mountain/mapgen/hub.cpp` | `game5/engine/mapgen/hub.ts` | planHub hubClear groomHub layTunnels bedOf pressBed hubAt outsideHub EDGE_SCALE BED_EASE |
| `games/fall_line/kits/mountain/mapgen/hub.hpp` | `game5/engine/mapgen/hub.ts` | planHub hubClear groomHub layTunnels hubAt outsideHub HubPlan FloorPoint Hub WindTunnel |
| `games/fall_line/kits/mountain/mapgen/kickers.cpp` | `game5/engine/mapgen/kickers.ts` | layTrackKickers layOffKickers stampKicker |
| `games/fall_line/kits/mountain/mapgen/kickers.hpp` | `game5/engine/mapgen/kickers.ts` | layTrackKickers publishTrackKickers layOffKickers stampKicker onKicker |
| `games/fall_line/kits/mountain/mapgen/lanes.cpp` | `game5/engine/mapgen/lanes.ts` |  |
| `games/fall_line/kits/mountain/mapgen/lanes.hpp` | `game5/engine/mapgen/lanes.ts` |  |
| `games/fall_line/kits/mountain/mapgen/lift_chain.cpp` | `game5/engine/mapgen/lift-chain.ts` | chainBottom chainWay wayTarget wayLevels rectOff pressWay pressBox regradeLeg leaves RAMP_FLANK searchAims AIM_MARGIN AIM_STEP (the real face's `most`, `hold`) |
| `games/fall_line/kits/mountain/mapgen/lift_chain.hpp` | `game5/engine/mapgen/lift-chain.ts` | chainBottom chainWay layChain wayFalls keepsChain chainOf offWay offQueue groomWay pressWay regradeLeg |
| `games/fall_line/kits/mountain/mapgen/lift_line.hpp` | `game5/engine/game/lift-line.ts` | ringFrame letGoOf queueLane LIFT_LOOK CORRAL_TAIL DRAG_ARM |
| `games/fall_line/kits/mountain/mapgen/links.cpp` | `game5/engine/mapgen/links.ts` |  |
| `games/fall_line/kits/mountain/mapgen/links.hpp` | `game5/engine/mapgen/links.ts` |  |
| `games/fall_line/kits/mountain/mapgen/massif.cpp` | `game5/engine/mapgen/massif.ts` | planMassif bakeMassif ridgeShare steepShare benchShare massifRow heightAt readFace faceLift (the town and the hints wait for M4d3) |
| `games/fall_line/kits/mountain/mapgen/massif.hpp` | `game5/engine/mapgen/massif.ts` | planMassif bakeMassif ridgeShare |
| `games/fall_line/kits/mountain/mapgen/net_index.cpp` | `game5/engine/mapgen/net-index.ts` |  |
| `games/fall_line/kits/mountain/mapgen/net_index.hpp` | `game5/engine/mapgen/net-index.ts` |  |
| `games/fall_line/kits/mountain/mapgen/network.cpp` | `game5/engine/mapgen/network.ts` |  |
| `games/fall_line/kits/mountain/mapgen/network.hpp` | `game5/engine/mapgen/network.ts` |  |
| `games/fall_line/kits/mountain/mapgen/network_build.cpp` | `game5/engine/mapgen/network-build.ts` |  |
| `games/fall_line/kits/mountain/mapgen/network_build.hpp` | `game5/engine/mapgen/network-build.ts` |  |
| `games/fall_line/kits/mountain/mapgen/network_stamp.cpp` | `game5/engine/mapgen/network-build.ts` | networkStamp onCore stampRun pastJunction |
| `games/fall_line/kits/mountain/mapgen/network_stamp.hpp` | `game5/engine/mapgen/network-build.ts` | networkStamp onCore stampRun NetworkStamp |
| `games/fall_line/kits/mountain/mapgen/packed.cpp` | `game5/engine/mapgen/real-face.ts`, `game5/engine/mapgen/real-hints.ts` | the zig-zag varint and base64 codec both decoders shared |
| `games/fall_line/kits/mountain/mapgen/park.cpp` | `game5/engine/mapgen/trick-field.ts`, `game5/engine/mapgen/resort-park.ts` | trickKicker planTrickField stampTrickField parkCourse stampPark |
| `games/fall_line/kits/mountain/mapgen/park.hpp` | `game5/engine/mapgen/trick-field.ts` | ParkAsk ParkLine planTrickField stampTrickField |
| `games/fall_line/kits/mountain/mapgen/query.cpp` | `game5/engine/mapgen/query.ts` | nearestTrackPoint nearestWithin |
| `games/fall_line/kits/mountain/mapgen/query.hpp` | `game5/engine/mapgen/query.ts` | nearestTrackPoint nearestWithin trackPointAt |
| `games/fall_line/kits/mountain/mapgen/real_face.cpp` | `game5/engine/mapgen/real-face.ts`, `game5/scripts/lib/real-face-crops.mjs` | decode faceHeight faceMean faceExtreme globeAt mapAt; encode from `game5/scripts/real-faces.mjs` |
| `games/fall_line/kits/mountain/mapgen/real_face.hpp` | `game5/engine/mapgen/real-face.ts`, `game5/engine/mapgen/real-faces-index.ts` | RealFace FaceData FACE_GRID realFace faceHeight globeAt mapAt |
| `games/fall_line/kits/mountain/mapgen/real_face_crops.hpp` | `game5/scripts/lib/real-face-crops.mjs` | FACES SIZE (scale 1 dropped) |
| `games/fall_line/kits/mountain/mapgen/real_faces/` | `game5/engine/mapgen/real-faces/`, `game5/engine/mapgen/real-faces-index.ts` | the faces' heights, baked again by the engine's own bake, the same bits |
| `games/fall_line/kits/mountain/mapgen/real_hints.cpp` | `game5/engine/mapgen/real-hints.ts`, `game5/engine/mapgen/real-face.ts` | decode realHints faceHasHints realFaceTrees faceCoverAt (houses, streets, the town and water not carried) |
| `games/fall_line/kits/mountain/mapgen/real_hints/` | `game5/engine/mapgen/real-hints/`, `game5/engine/mapgen/real-hints-index.ts` | the faces' hints, baked again by the engine's own bake |
| `games/fall_line/kits/mountain/mapgen/real_lean.cpp` | `game5/engine/mapgen/real-hints.ts`, `game5/engine/mapgen/resort.ts`, `game5/engine/mapgen/resort-woods.ts` | leanStation leanLift pisteFor pisteVia pisteAhead alongPiste pisteWidth billedColour |
| `games/fall_line/kits/mountain/mapgen/regions.cpp` | `game5/engine/mapgen/regions.ts` | REGIONS treeKindAt scaleCount |
| `games/fall_line/kits/mountain/mapgen/regions.hpp` | `game5/engine/mapgen/regions.ts` | regionRow treeKindAt |
| `games/fall_line/kits/mountain/mapgen/resort.cpp` | `game5/engine/mapgen/resort.ts` | planResort placeStations SLOTS TILT TALL_TILT ROAD_ROW |
| `games/fall_line/kits/mountain/mapgen/resort.hpp` | `game5/engine/mapgen/resort.ts` | planResort placeStations ROAD_ROW LiftPlan |
| `games/fall_line/kits/mountain/mapgen/resort_access.cpp` | `game5/engine/mapgen/resort-build.ts` | attemptResort planRuns settleDrags clearStations dragTopsOf |
| `games/fall_line/kits/mountain/mapgen/resort_build.cpp` | `game5/engine/mapgen/resort-build.ts` | attemptResort layChain pressPads |
| `games/fall_line/kits/mountain/mapgen/resort_build.hpp` | `game5/engine/mapgen/resort-build.ts` | attemptResort buildResort ResortAttempt |
| `games/fall_line/kits/mountain/mapgen/resort_courses.cpp` | `game5/engine/mapgen/resort-build.ts` | attemptResort (the woods, the day's bearings, the courses) |
| `games/fall_line/kits/mountain/mapgen/resort_features.cpp` | `game5/engine/mapgen/resort-build.ts` | attemptResort distanceTo RAMP_GROOM |
| `games/fall_line/kits/mountain/mapgen/resort_graded.cpp` | `game5/engine/mapgen/resort-build.ts` | attemptResort scaledRow |
| `games/fall_line/kits/mountain/mapgen/resort_level.cpp` | `game5/engine/mapgen/resort-level.ts` | resortLevel |
| `games/fall_line/kits/mountain/mapgen/resort_level.hpp` | `game5/engine/mapgen/resort-level.ts` | resortLevel |
| `games/fall_line/kits/mountain/mapgen/resort_rules.hpp` | `game5/engine/mapgen/resort-rules.ts` | RESORT_RULES TREE_LINE_MASSIF |
| `games/fall_line/kits/mountain/mapgen/resort_woods.cpp` | `game5/engine/mapgen/resort-woods.ts` | WOODS woodsAtDepth tallAtDepth |
| `games/fall_line/kits/mountain/mapgen/resort_woods.hpp` | `game5/engine/mapgen/resort-woods.ts` | WOODS woodsAtDepth tallAtDepth |
| `games/fall_line/kits/mountain/mapgen/route_features.cpp` | `game5/engine/mapgen/route-features.ts` | turnOf stationAt stampGap fellOnRoutes layRouteJumps |
| `games/fall_line/kits/mountain/mapgen/route_features.hpp` | `game5/engine/mapgen/route-features.ts` | fellOnRoutes layRouteJumps |
| `games/fall_line/kits/mountain/mapgen/rules.hpp` | `game5/engine/mapgen/rules.ts` | LEVEL_RULES inBand withinBand bendFloor |
| `games/fall_line/kits/mountain/mapgen/run_start.cpp` | `game5/engine/mapgen/run-start.ts` |  |
| `games/fall_line/kits/mountain/mapgen/run_start.hpp` | `game5/engine/mapgen/run-start.ts` |  |
| `games/fall_line/kits/mountain/mapgen/ski_cross.cpp` | `game5/engine/mapgen/ski-cross.ts` | pickStretch corners lay poseAt baseProfile cutStart rollers jump stepDown layFeatures bankAt across skiCrossCourseOf setSkiCross courseOver |
| `games/fall_line/kits/mountain/mapgen/ski_cross.hpp` | `game5/engine/mapgen/ski-cross.ts` | setSkiCross skiCrossCourseOf SkiCrossCourse CrossFeature |
| `games/fall_line/kits/mountain/mapgen/ski_jump.cpp` | `game5/engine/mapgen/ski-jump.ts` | hillOf buildProfile edgeSpeed designGate jumpDistanceAt measuredDistance setSkiJump cutUnder |
| `games/fall_line/kits/mountain/mapgen/ski_jump.hpp` | `game5/engine/mapgen/ski-jump.ts`, `ski-jump-types.ts` | HillElements SkiJumpProfile skiJumpProfile setSkiJump skiJumpHeightAt |
| `games/fall_line/kits/mountain/mapgen/ski_routes.cpp` | `game5/engine/mapgen/ski-routes.ts` | STEPS DROPS Heap laySkiRoutes threadTrees dropsOn stationsOf steepestAlong |
| `games/fall_line/kits/mountain/mapgen/ski_routes.hpp` | `game5/engine/mapgen/ski-routes.ts` | RouteGround DROP_SPAN steepestAlong laySkiRoutes |
| `games/fall_line/kits/mountain/mapgen/slalom.cpp` | `game5/engine/mapgen/slalom.ts` | slalomStretch layGates layAt dealCombos comboSize fitBends courseOver setSlalom slalomLineAt |
| `games/fall_line/kits/mountain/mapgen/slalom.hpp` | `game5/engine/mapgen/slalom.ts` | SlalomStretch slalomStretch setSlalom slalomLineAt SlalomCourse |
| `games/fall_line/kits/mountain/mapgen/spawn.cpp` | `game5/engine/mapgen/spawn.ts` | chooseStart gridOnTrack layCheckpoints |
| `games/fall_line/kits/mountain/mapgen/spawn.hpp` | `game5/engine/mapgen/spawn.ts` | chooseStart gridOnTrack layCheckpoints startGateArc |
| `games/fall_line/kits/mountain/mapgen/speed_course.cpp` | `game5/engine/mapgen/speed-course.ts` | pisteBendAt trapArc racingLine lineOffset gateArcs speedLineAt |
| `games/fall_line/kits/mountain/mapgen/speed_course.hpp` | `game5/engine/mapgen/speed-course.ts` | LINE_STEP speedLineAt |
| `games/fall_line/kits/mountain/mapgen/speed_events.cpp` | `game5/engine/mapgen/turn-course.ts` | mostVerticalCourseOf loweredStart gateArcs crestsOf turnCourse; downhill.ts downhillCourseOf setDownhill courseOver; super-g.ts superGStart setSuperG; giant-slalom.ts giantSlalomStart setGiantSlalom (clearTowers waits for the lifts' towers on the map) |
| `games/fall_line/kits/mountain/mapgen/speed_events.hpp` | `game5/engine/mapgen/downhill.ts` | downhillCourseOf setDownhill; super-g.ts superGCourseOf superGStart setSuperG; giant-slalom.ts giantSlalomCourseOf giantSlalomStart setGiantSlalom |
| `games/fall_line/kits/mountain/mapgen/speed_ski.cpp` | `game5/engine/mapgen/speed-ski.ts` | hullOf roundProfile readLine tuckDown stopOn sampleAt lerpAt clearOf findTrack arcAlong heightAt zoneSpeed gradeTrack across setSpeedSki runOver speedSkiAim speedSkiLines |
| `games/fall_line/kits/mountain/mapgen/speed_ski.hpp` | `game5/engine/mapgen/speed-ski.ts` | setSpeedSki speedSkiAim speedSkiLines hullOf SpeedSkiCourse |
| `games/fall_line/kits/mountain/mapgen/station_clear.cpp` | `game5/engine/mapgen/station-clear.ts` | bottomFootprint clearStations clearBottom clearDrag candidates standsLevel SLIDES DRAG_TOP DRAG_FOOT |
| `games/fall_line/kits/mountain/mapgen/station_clear.hpp` | `game5/engine/mapgen/station-clear.ts` | bottomFootprint clearStations standsLevel StationGround StationGround.level |
| `games/fall_line/kits/mountain/mapgen/station_pad.cpp` | `game5/engine/mapgen/station-pad.ts` | pressPads levelPad cutApproach unloadRise relevelPads groomPads dragTop |
| `games/fall_line/kits/mountain/mapgen/station_pad.hpp` | `game5/engine/mapgen/station-pad.ts` | padShape pressPads relevelPads groomPads padSurface dragTop dragTopsOf unloadPoint cutApproach |
| `games/fall_line/kits/mountain/mapgen/straight_venue.cpp` | `game5/engine/mapgen/straight-venue.ts` | findLine gradeVenue originalOf nearStations |
| `games/fall_line/kits/mountain/mapgen/straight_venue.hpp` | `game5/engine/mapgen/straight-venue.ts` | VenueProfile VenueRule VenueLine findLine gradeVenue (the pen, the landing shaper and the mogul lines not carried) |
| `games/fall_line/kits/mountain/mapgen/summit_ramps.cpp` | `game5/engine/mapgen/summit-ramps.ts` | rampRoom roomBlocked nearRoom evenFall rampTo planRamps betterRamp overlaps eachCell headIndex layRamps pressRamps groomRamps offOwn nearLine rankRamps chooseRamps JOINT_KEEP JOINT_APART JOINT_TRIES |
| `games/fall_line/kits/mountain/mapgen/summit_ramps.hpp` | `game5/engine/mapgen/summit-ramps.ts` | rampRoom roomBlocked nearRoom RampFit RampRoom RunCover rampFrame rampHeight offRamp layRamps groomRamps nearLine |
| `games/fall_line/kits/mountain/mapgen/sun.cpp` | `game5/engine/mapgen/sun.ts` | dealSun declinationOf faceTheSun sunOffFace |
| `games/fall_line/kits/mountain/mapgen/sun.hpp` | `game5/engine/mapgen/sun.ts` | declinationOf sunWindow dealSun faceTheSun |
| `games/fall_line/kits/mountain/mapgen/surface.cpp` | `game5/engine/mapgen/surface.ts` | layCrust foldSurface |
| `games/fall_line/kits/mountain/mapgen/surface.hpp` | `game5/engine/mapgen/surface.ts` | layCrust foldSurface |
| `games/fall_line/kits/mountain/mapgen/terrain.cpp` | `game5/engine/mapgen/terrain.ts` | planTerrain bakeCountry |
| `games/fall_line/kits/mountain/mapgen/terrain.hpp` | `game5/engine/mapgen/terrain.ts` | planTerrain bakeCountry descentAt flankAt |
| `games/fall_line/kits/mountain/mapgen/track.cpp` | `game5/engine/mapgen/track.ts` | drawPiste gradePiste stampCorridor bendRoom |
| `games/fall_line/kits/mountain/mapgen/track.hpp` | `game5/engine/mapgen/track.ts` | drawPiste gradePiste stampCorridor tightestBend windowGrades minSeparation |
| `games/fall_line/kits/mountain/mapgen/types.hpp` | `game5/engine/mapgen/types.ts` | Level TrackPoint Checkpoint Kicker Cliff TreeDef Weather Sun GenerateOptions SkiJumpHill VenueSurface |
| `games/fall_line/kits/mountain/mapgen/venue_rules.hpp` | `game5/engine/mapgen/trick-rules.ts` | R37 R43 SKI_JUMP_RULE |
| `games/fall_line/kits/mountain/mapgen/versions.hpp` | `game5/engine/mapgen/versions.ts` | generatorTraits GENERATOR_VERSIONS CURRENT_GENERATOR_VERSION singlePiste |
| `games/fall_line/kits/mountain/mapgen/weather.cpp` | `game5/engine/mapgen/weather.ts` | dealWeather windIn |
| `games/fall_line/kits/mountain/mapgen/weather.hpp` | `game5/engine/mapgen/weather.ts` | dealWeather sunsetOf WEATHER_KINDS |
| `games/fall_line/kits/paramotor/acro.cpp` | `game5/engine/game/para-acro.ts`, `para.ts` | keptWay riserRig riserLift biteRears reflexOf heldOf heldShare holdPitch countSwing fallenIn readLoad stepTangled (hangOnLines left to the renderer) |
| `games/fall_line/kits/paramotor/acro.hpp` | `game5/engine/game/para-acro.ts`, `defs/para.ts` | PARA.acro |
| `games/fall_line/kits/paramotor/air.cpp` | `game5/engine/game/para-air.ts` | paraAirAt eddyUp levelWind |
| `games/fall_line/kits/paramotor/air.hpp` | `game5/engine/game/para-air.ts` | paraAirAt ParaAir |
| `games/fall_line/kits/paramotor/para.cpp` | `game5/engine/game/para.ts`, `canopy.ts` | stepPara dropPara readyPara (the wing's polar, folds and lines restated) |
| `games/fall_line/kits/paramotor/para.hpp` | `game5/engine/game/para-state.ts`, `para.ts` | ParaState ParaControls |
| `games/fall_line/kits/paramotor/pilot.cpp` | `game5/engine/game/para-pilot.ts` | paraPilot |
| `games/fall_line/kits/paramotor/pilot.hpp` | `game5/engine/game/para-pilot.ts` | paraPilot ParaAim |
| `games/fall_line/kits/paramotor/spec.hpp` | `game5/engine/game/defs/para.ts` | PARA |
| `games/fall_line/kits/skier/anatomy.cpp` | `game5/engine/game/defs/anatomy.ts` | BODY_PARTS INJURIES (the blunt, load, drawer, twist and bend rows) |
| `games/fall_line/kits/skier/anatomy.hpp` | `game5/engine/game/defs/anatomy.ts` | BodyPart Mechanism Facing InjuryDef BONE_KINDS ORGAN_KINDS INJURY |
| `games/fall_line/kits/skier/app/ride_bed.cpp` | `game5/pwa/src/game/audio/ride-bed.ts` | createRideBed |
| `games/fall_line/kits/skier/app/ride_bed.hpp` | `game5/pwa/src/game/audio/ride-bed.ts` | RideBed createRideBed |
| `games/fall_line/kits/skier/app/snow_bed.cpp` | `game5/pwa/src/game/audio/snow-voice.ts` | skiVoiceOf snowTargets |
| `games/fall_line/kits/skier/app/snow_bed.hpp` | `game5/pwa/src/game/audio/snow-voice.ts` | SkiVoice SnowVoice SnowMix SnowLayer SNOW_LAYERS SNOW_GLIDE snowTargets |
| `games/fall_line/kits/skier/app/wind_bed.cpp` | `game5/pwa/src/game/audio/wind-voice.ts` | windTargets WIND_FULL WIND_TOP |
| `games/fall_line/kits/skier/app/wind_bed.hpp` | `game5/pwa/src/game/audio/wind-voice.ts` | WindVoice WindMix WindLayer WIND_LAYERS WIND_GLIDE windTargets |
| `games/fall_line/kits/skier/body.cpp` | `game5/engine/game/body.ts`, `game5/engine/game/body-bones.ts`, `game5/engine/game/gore.ts` | blowOf riskOf energyOver trunkOnSkis landing fall judge struckOn sideOf severityOf diesOf mortality |
| `games/fall_line/kits/skier/body.hpp` | `game5/engine/game/body.ts`, `game5/engine/game/state.ts` | BodyState Injury Impact stepBody mendBody |
| `games/fall_line/kits/snowmobile/body.cpp` | `game5/engine/game/sled-body.ts` | rideSled hullContacts landingPitch deriveSled sledLockAt |
| `games/fall_line/kits/snowmobile/body.hpp` | `game5/engine/game/sled-body.ts` | rideSled SledStepReport deriveSled |
| `games/fall_line/kits/snowmobile/drive.cpp` | `game5/engine/game/sled-drive.ts` | powerShare rpmAtTop maxDriveForce driveForce rpmGoal stepBelt stepRpm |
| `games/fall_line/kits/snowmobile/drive.hpp` | `game5/engine/game/sled-drive.ts` | powerShare driveForce stepBelt stepRpm |
| `games/fall_line/kits/snowmobile/pilot.cpp` | `game5/engine/game/sled-pilot.ts` | sledPilot dodge |
| `games/fall_line/kits/snowmobile/pilot.hpp` | `game5/engine/game/sled-pilot.ts` | sledPilot SledAim |
| `games/fall_line/kits/snowmobile/sled.cpp` | `game5/engine/game/sled.ts` | sledSolids sledBounds judgeLanding standSled riderFrame |
| `games/fall_line/kits/snowmobile/sled.hpp` | `game5/engine/game/sled-state.ts`, `sled.ts` | SledState SledControls SledContact standSled |
| `games/fall_line/kits/snowmobile/spec.hpp` | `game5/engine/game/defs/sled.ts` | SLED SLED_PROBES sledMass sledInertia SledProbe SledSuspension |
| `games/fall_line/labs/army_flight_lab.cpp` | `game5/scripts/army-flight.mjs` | the army's helicopters shown (here measured: the helicopters table and every machine's path, per scenario) |
| `games/fall_line/labs/army_lab.cpp` | `game5/scripts/army-ground.mjs` | the ground army shown (here measured: the army table and every soldier's path, per scenario) |
| `games/fall_line/labs/army_para_lab.cpp` | `game5/scripts/army-flight.mjs` | the army's paramotors shown (here measured: the paramotors table, every rig's path and height, per scenario) |
| `games/fall_line/labs/army_sled_lab.cpp` | `game5/scripts/army-ground.mjs` | the army's snowmobiles shown (here measured: the sleds table and every machine's path, per scenario) |
| `games/fall_line/labs/army_vehicle_lab.cpp` | `game5/scripts/army-ground.mjs` | the army's vehicles shown (here measured: the vehicles table, every vehicle's track and distance from him, per scenario) |
| `games/fall_line/labs/gunfire_lab.cpp` | `game5/scripts/gunfire-table.mjs` | the gunfire's table (here the range table by weapon, range, rules and target, and a seed-38 hunt's fire) |
| `games/fall_line/labs/lift_ride_lab.cpp` | `game5/scripts/lift-ride-preview.mjs` | the lift ride shown (here measured as a table, every lift ridden from its load zone to its top) |
| `games/fall_line/sim/army.cpp` | `game5/engine/game/army-ground.ts`, `army-lift.ts`, `army-wave.ts` | stepGround chase tryArrest writeTroops sendLiftSquads stepLiftTroops liftFor wayDown sendWave sendWaves retireWaves climbWithWave (the landings, the fire, the cover ring and the men on foot not carried) |
| `games/fall_line/sim/army.hpp` | `game5/engine/game/army-ground.ts`, `army-lift.ts`, `army-wave.ts` | stepGround liftFor wayDown armyTroops |
| `games/fall_line/sim/army_door.cpp` | `game5/engine/game/army.ts` | gunId man fight (the door guns; the gunners as pursuers not carried, the crab in echelon added) |
| `games/fall_line/sim/army_door.hpp` | `game5/engine/game/army.ts` | man fight |
| `games/fall_line/sim/army_drive.cpp` | `game5/engine/game/army-drive.ts` | wayCost chooseWay tunnelWithin |
| `games/fall_line/sim/army_drive.hpp` | `game5/engine/game/army-drive.ts` | DriveRead TerrainRead wayCost chooseWay tunnelWithin |
| `games/fall_line/sim/army_heli.cpp` | `game5/engine/game/army.ts`, `army-ground.ts` | stepArmy call arrive circleWay huntWant homeWant fly settle levelOut slideDoors writePursuers askLandings workLanding (the guns not carried; the ram, the fall and the wreck in `army_steal.cpp`) |
| `games/fall_line/sim/army_heli.hpp` | `game5/engine/game/army.ts` | stepArmy landing armyHelis |
| `games/fall_line/sim/army_heli_rules.hpp` | `game5/engine/game/defs/army.ts`, `defs/army-heli.ts`, `defs/army-ground.ts` | ARMY ARMY_HELI ARMY_GROUND (the landing, the rope, the approach, the dismount, the leapfrog) |
| `games/fall_line/sim/army_land.cpp` | `game5/engine/game/army-land.ts`, `army.ts` | landingSpot armyFloor ropeHover |
| `games/fall_line/sim/army_land.hpp` | `game5/engine/game/army-land.ts` | LandSpot landingSpot |
| `games/fall_line/sim/army_para.cpp` | `game5/engine/game/army-para.ts` | freshPara launchPara flyPara huntPara trackRound heightFor handsFor leavePara fireRifle downPara fallPara (handsFor's crab and stall margin left to `paramotor::para_pilot`, the wing flown by the free ride's own physics; meetPara, the stolen helicopter's ram and wash, not carried) |
| `games/fall_line/sim/army_para.hpp` | `game5/engine/game/army-para.ts` | freshPara launchPara huntPara leavePara |
| `games/fall_line/sim/army_para_rules.hpp` | `game5/engine/game/defs/army-air.ts` | ARMY_AIR (the paramotors' rows) |
| `games/fall_line/sim/army_rules.hpp` | `game5/engine/game/defs/army-ground.ts`, `defs/army-wave.ts` | ARMY_GROUND ARMY_WAVE |
| `games/fall_line/sim/army_sled.cpp` | `game5/engine/game/army-sled.ts` | stepArmySleds sledPad setOff chase halt home dismount watch writeCrews |
| `games/fall_line/sim/army_sled.hpp` | `game5/engine/game/army-sled.ts` | stepArmySleds sledPad crewed |
| `games/fall_line/sim/army_sled_rules.hpp` | `game5/engine/game/defs/army-sled.ts` | ARMY_SLED |
| `games/fall_line/sim/army_state.hpp` | `game5/engine/game/army-state.ts` | Soldier ArmyState |
| `games/fall_line/sim/army_steal.cpp` | `game5/engine/game/army-steal.ts`, `army.ts` | ARMY_PILOT_DOOR armyHeliDoor ARMY_HELI_SOURCE (taken at the pilot's door) and the ram, the fall and the wreck |
| `games/fall_line/sim/army_steal.hpp` | `game5/engine/game/army-steal.ts` | armyHeliDoor ARMY_HELI_SOURCE |
| `games/fall_line/sim/army_steal_rules.hpp` | `game5/engine/game/defs/army.ts` | ARMY (the ram and the fall) |
| `games/fall_line/sim/army_troop.cpp` | `game5/engine/game/army-troop.ts` | goToward stopHere watchProgress slopeAlong wayToward |
| `games/fall_line/sim/army_troop.hpp` | `game5/engine/game/army-troop.ts` | goToward stopHere watchProgress slopeAlong |
| `games/fall_line/sim/army_vehicle.cpp` | `game5/engine/game/army-vehicle.ts`, `army-vehicle-body.ts` | roadIn callVehicles setOff looks nextPoint driveTo watch rest unload startDrop steep carry hunt traverse goHome stepArmyVehicles writeCrews; specOf sayVehicle rearOf moveVehicle (halt, muzzleOf and the gun not carried: M15d3b; holdOffVehicles carried as the right of way in `blocked`) |
| `games/fall_line/sim/army_vehicle.hpp` | `game5/engine/game/army-vehicle.ts`, `army-vehicle-body.ts` | callVehicles stepArmyVehicles specOf rearOf |
| `games/fall_line/sim/army_vehicle_rules.hpp` | `game5/engine/game/defs/army-vehicle.ts` | ARMY_VEHICLE |
| `games/fall_line/sim/free.cpp` | `game5/engine/game/skied.ts`, `course.ts` | runUnder noteRun noteSkied leftRunPoint skiedResetPoint freeSpawn |
| `games/fall_line/sim/free.hpp` | `game5/engine/game/skied.ts`, `course.ts` | runUnder noteRun noteSkied leftRunPoint skiedResetPoint freeSpawn |
| `games/fall_line/sim/gunfire.cpp` | `game5/engine/game/gunfire.ts` | gunDraw armGun disarmGun rulesOf gunReady fireAt flightTime speedAt energyAt aimPoint stepGunfire fireRound flyRound wound (the rockets and shells, the machines' damage, the cabin share and the player's own gun not carried) |
| `games/fall_line/sim/gunfire.hpp` | `game5/engine/game/gunfire.ts` | armGun fireAt stepGunfire flightTime speedAt energyAt |
| `games/fall_line/sim/gunfire_body.cpp` | `game5/engine/game/gunfire-body.ts` | bodyCentre capsuleHit BONES fromBehind bodyHit passDistance (the points off the standing stance here, not the thrown body's) |
| `games/fall_line/sim/gunfire_body.hpp` | `game5/engine/game/gunfire-body.ts` | bodyHit passDistance |
| `games/fall_line/sim/gunfire_state.hpp` | `game5/engine/game/gunfire-state.ts` | Gun Round GunfireState AimTarget FireRules |
| `games/fall_line/sim/heli_outing.cpp` | `game5/engine/sim/bot.ts`, `game5/engine/game/heli-pilot.ts` | the bot on the skid (pilotControls to an aim); the outing to a run's head and down on skis |
| `games/fall_line/sim/heli_outing.hpp` | `game5/engine/sim/bot.ts` | the bot on the skid |
| `games/fall_line/sim/heli_ride.cpp` | `game5/engine/game/heli.ts`, `heli-pad.ts` | stepHeli controlsFor crash park hold release drop heliWithin board startAgain openSpotNear leanOver clearAt summitward |
| `games/fall_line/sim/heli_ride.hpp` | `game5/engine/game/heli.ts`, `heli-pad.ts`, `heli-state.ts`, `defs/heli.ts` | stepHeli heliWithin heliDown HeliPhaseEvent HELI.pad HELI.board HELI.drop HELI.home HELI.crash |
| `games/fall_line/sim/lift_ride.cpp` | `game5/engine/game/lift-ride.ts`, `lift-board.ts` | stepLiftRide stepChairWait carrierPassing letGo setOff (the boarding ring, the queue, the gondola's platform, the hands, the swing and the skip not carried) |
| `games/fall_line/sim/lift_ride.hpp` | `game5/engine/game/lift-ride.ts`, `lift-board.ts` | stepLiftRide stepChairWait letGo |
| `games/fall_line/sim/para_outing.cpp` | `game5/engine/game/para-pilot.ts`, `game5/engine/sim/bot.ts` | paraPilot (the outing's stretch, spiral and final are the engine's own) |
| `games/fall_line/sim/para_outing.hpp` | `game5/engine/game/para-pilot.ts` | paraPilot |
| `games/fall_line/sim/para_ride.cpp` | `game5/engine/game/para.ts`, `step.ts` | paraStartOf freshPara startPara paraControls paraHeld paraPress (the free ride's para option) |
| `games/fall_line/sim/para_ride.hpp` | `game5/engine/game/para.ts` | paraStartOf startPara paraRigged paraHeld paraPress |
| `games/fall_line/sim/sled_outing.cpp` | `game5/engine/sim/bot.ts`, `game5/engine/game/sled-pilot.ts` | the bot on the boards (sledPilot to an aim); the outing up a run and down on skis is the engine's own |
| `games/fall_line/sim/sled_outing.hpp` | `game5/engine/sim/bot.ts` | the bot on the boards |
| `games/fall_line/sim/sled_ride.cpp` | `game5/engine/game/sled.ts`, `sled-pad.ts` | stepSled board hop throwOff leave remount mount hold letGo sledWithin sledControls parkedAt freshSled sledSpotOf findSpot clearAt leanOver (the fire, the wreck, the stolen machines, the rocks, the posts, the grace and the log buck not carried) |
| `games/fall_line/sim/sled_ride.hpp` | `game5/engine/game/sled.ts`, `sled-pad.ts`, `sled-state.ts`, `defs/sled.ts` | stepSled sledWithin sledControls SledMode SledPhaseEvent SLED.pad SLED.board SLED.hop SLED.idleFor |
| `games/fall_line/sim/wanted.cpp` | `game5/engine/game/wanted.ts` | raiseHeat setWanted arrestSkier seesQuarry throughWoods underCover stepWanted groundWave wavesSent |
| `games/fall_line/sim/wanted.hpp` | `game5/engine/game/wanted.ts` | quarryOf raiseHeat setWanted arrestSkier arrestedOf survivedOf rosterOf groundWave wavesSent seesQuarry throughWoods underCover stepWanted |
| `games/fall_line/sim/wanted_rules.hpp` | `game5/engine/game/defs/wanted.ts` | WANTED WantedRoster WaveMix GroundWaves PursuerKind WantedCause |
| `games/fall_line/sim/wanted_state.hpp` | `game5/engine/game/wanted-state.ts` | Pursuer WantedEnd WantedState WantedEvent |
| `games/fall_line/sim/weapons_rules.hpp` | `game5/engine/game/defs/weapons.ts` | WEAPONS GUNFIRE (the guns: rifle, lmg, doorGun) |
| `games/fall_line/sound/bank.cpp` | `game5/pwa/src/game/audio/bank.ts` | RUN_BANK |
| `games/fall_line/sound/bank.hpp` | `game5/pwa/src/game/audio/bank.ts` | RUN_BANK |
| `games/fall_line/sound/listener.hpp` | `game5/pwa/src/game/audio/listener.ts` | Listener LISTENERS listenerFor |
| `games/fall_line/sound/mix.hpp` | `game5/pwa/src/game/settings.ts`, `audio/bus.ts` | mixOf setAudioVolumes |
| `games/fall_line/sound/route.cpp` | `game5/pwa/src/game/audio/route.ts` | soundForEvent soundsForStep |
| `games/fall_line/sound/route.hpp` | `game5/pwa/src/game/audio/route.ts` | soundForEvent soundsForStep |
| `games/shooters_edge/classic/content/files.cpp` (`files_as_listed`) | Quake III Arena `code/qcommon/files.c` | FS_ListFilteredFiles FS_AddFileToList FS_ReturnPath (the depth rule) |
| `games/shooters_edge/classic/content/load_order.cpp` (Quake III Arena's order) | Quake III Arena `code/qcommon/files.c`, `common.c` | FS_AddGameDirectory paksort (the folder first, its `.pk3` files over it in FS_PathCmp order), Com_Init's `exec default.cfg`, `q3config.cfg`, `autoexec.cfg`, then Com_StartupVariable and Com_AddStartupCommands |
| `games/shooters_edge/classic/content/materials.cpp` | Quake III Arena `code/renderer/tr_shader.c`, `tr_image.c`, `code/client/cl_cin.c` | ScanAndLoadShaderFiles (the listing and the read) R_FindImageFile (the `.tga` to `.jpg` rule, through `bsp::picture_file`) CIN_PlayCinematic (when a video plays) |
| `games/shooters_edge/classic/content/open.cpp` (`open_picture`) | Quake III Arena `code/renderer/tr_image.c` | R_LoadImage: the kind by the name's ending, a `.tga` tried as `.jpg`; LoadTGA's types (2, 10, 3) are a part of what `assets::decode_tga` reads |
| `games/shooters_edge/classic/protocol/channel.cpp` | `porting/shooters-edge/protocol.md` (clean room) | the net channel, reliable bit, qport, rate, clear time, dupe (§ The net channel) |
| `games/shooters_edge/classic/protocol/info.cpp` | `porting/shooters-edge/protocol.md` (clean room) | info strings, star keys, names (§ User info) |
| `games/shooters_edge/classic/protocol/wire.cpp` | `porting/shooters-edge/protocol.md` (clean room), `vectors/quantize.txt` | coords angles angle16 fields CRC-16 (§ Quantization) |
| `games/shooters_edge/classic/rulesets.cpp` | `porting/shooters-edge/rulesets.md` (clean room) | the QuakeWorld rulesets' locks and match refusals, `*rsn`, the `f_ruleset` question, answer and 20 s pace (Part A) |
| `games/shooters_edge/games/q1/net/qw_checksum_table.cpp` | `porting/shooters-edge/vectors/checksum_table.txt` (a wire constant) | the move checksum key table (§ The move checksum) |
| `games/shooters_edge/games/q1/net/qw_delta.cpp` | `porting/shooters-edge/protocol.md` (clean room) | U_* PF_* packetentities deltapacketentities playerinfo (§ Entities, § Players) |
| `games/shooters_edge/games/q1/net/qw_ext.cpp` | `porting/shooters-edge/protocol.md` (clean room) | the extension families and bits, the first tier (§ Extensions) |
| `games/shooters_edge/games/q1/net/qw_frame.cpp` | `porting/shooters-edge/protocol.md` (clean room), `gameloop.md` | the frame: playerinfo, packet entities, chokecount, stats (§ The frame) |
| `games/shooters_edge/games/q1/net/qw_server.cpp` | `porting/shooters-edge/protocol.md` (clean room) | ping status getchallenge connect rejects rcon (§ Connectionless) |
| `games/shooters_edge/games/q1/net/qw_signon.cpp` | `porting/shooters-edge/protocol.md` (clean room) | new pext soundlist modellist prespawn spawn skins begin download nextdl (§ Signon, § Downloads) |
| `games/shooters_edge/games/q1/net/qw_svc.cpp` | `porting/shooters-edge/protocol.md` (clean room) | every svc and clc id and layout, temp entities (§ Messages) |
| `games/shooters_edge/games/q1/net/qw_wire.cpp` | `porting/shooters-edge/protocol.md` (clean room), `vectors/checksum.txt` | the move checksum delta usercmd (§ The move checksum) |
| `games/shooters_edge/games/q1/server/bi_message.cpp` | `porting/shooters-edge/builtins.md` (clean room) | sound stuffcmd bprint sprint dprint lightstyle particle WriteByte..WriteEntity centerprint ambientsound multicast (§ The standard numbers) |
| `games/shooters_edge/games/q1/server/bi_monster.cpp` | `porting/shooters-edge/builtins.md` (clean room) | walkmove movetogoal checkbottom changeyaw (§ The monster moves) |
| `games/shooters_edge/games/q1/server/bi_settings.cpp` | `porting/shooters-edge/builtins.md` (clean room) | error objerror precache_* cvar cvar_set localcmd changelevel logfrag infokey registercvar cvar_string calltimeofday setpause precache_vwep_model |
| `games/shooters_edge/games/q1/server/bi_world.cpp` | `porting/shooters-edge/builtins.md` (clean room) | makevectors setmodel setsize traceline tracebox checkclient find findradius droptofloor pointcontents aim nextent makestatic setspawnparms eprint |
| `games/shooters_edge/games/q1/server/catalogue.cpp` | `porting/shooters-edge/builtins.md` (clean room) | the standard numbers 1..82 and the extension builtins, checkextension (§ The standard numbers, § The extension builtins) |
| `games/shooters_edge/games/q1/server/commands.cpp` | `porting/shooters-edge/builtins.md` (clean room) | UserCmd GE_ClientCommand ChatMessage UserInfo_Changed localinfo_changed ConsoleCmd GE_PausedTic GE_ShouldPause (§ The hooks) |
| `games/shooters_edge/games/q1/server/qc_server.cpp` | `porting/shooters-edge/builtins.md` (clean room), `progs.md`, `gameloop.md` | the hooks around the loop, SetNewParms SetChangeParms ClientConnect ClientDisconnect the spectator hooks, the extension fields (§ The hooks, § The extension fields) |
| `games/shooters_edge/games/q1/server/qvm_calls.cpp` | `porting/shooters-edge/qvm.md` (clean room), `builtins.md` | every system call 0..93 and the bound extension calls (§ 4) |
| `games/shooters_edge/games/q1/server/qvm_server.cpp` | `porting/shooters-edge/qvm.md` (clean room), `gameloop.md` | the map's start in the module's order, clients, client commands, the console, the runner (§ 3, § 6) |
| `games/shooters_edge/games/q3/client/q3_crosshair_name.cpp`, `q3_crosshair_name.hpp`; `games/q3/hud/q3_hud.cpp` (`crosshair_name`) | Quake III Arena `code/cgame/cg_draw.c` | CG_ScanForCrosshairEntity (a ray against the figures' boxes and one question to the world, where the game traces through both) CG_DrawCrosshairNames (the place, half strength, the second's fade) |
| `games/shooters_edge/games/q3/client/q3_effect_meshes.cpp`, `q3_effect_meshes.hpp` | Quake III Arena `code/cgame/cg_weapons.c`, `cg_effects.c`, `cg_localents.c` | CG_MissileHitWall CG_MakeExplosion CG_AddSpriteExplosion CG_RailTrail CG_LightningBolt CG_ShotgunPellet CG_Bleed CG_SpawnEffect CG_SmokePuff CG_RocketTrail CG_AddScaleFade CG_AddFallScaleFade (`q3_ball_look`, `q3_puff_look`, `q3_drip_look`, `q3_strip`, `q3_line_cut`) |
| `games/shooters_edge/games/q3/client/q3_gibs.cpp`, `q3_gibs.hpp` | Quake III Arena `code/cgame/cg_effects.c`, `cg_localents.c` | CG_GibPlayer CG_LaunchGib (`q3_gibs_thrown`) CG_AddFragment CG_ReflectVelocity CG_FragmentBounceMark (`q3_gib_step`) CG_BloodTrail (`q3_gib_drips`) SINK_TIME (`q3_gib_shown`) |
| `games/shooters_edge/games/q3/client/q3_hud_figures.cpp`, `q3_hud_figures.hpp`; `games/q3/hud/q3_hud.cpp` (`q3_flag_sway`) | Quake III Arena `code/cgame/cg_drawtools.c`, `cg_draw.c` | CG_Draw3DModel (the 30 degree view, the model before the eye) CG_DrawHead CG_DrawFlagModel (the fit by the model's box: 0.7 and 0.5 of its height over 0.268, the flag's sway) CG_DrawStatusBar (the distances of the box and the armour); the drawing itself is the engine's CPU mesh picture, not a scene |
| `games/shooters_edge/games/q3/client/q3_marks.cpp`, `q3_marks.hpp` | Quake III Arena `code/cgame/cg_marks.c`, `cg_players.c`, `cg_weapons.c` | CG_ImpactMark CG_AddMarks MARK_TOTAL_TIME MARK_FADE_TIME (`Q3Marks`, `q3_mark_colour`) CG_PlayerShadow SHADOW_DISTANCE (`q3_shadow_under`) |
| `games/shooters_edge/games/q3/client/q3_plum.cpp`, `q3_plum.hpp` | Quake III Arena `code/cgame/cg_effects.c`, `cg_localents.c` | CG_ScorePlum CG_AddScorePlum NUMBER_SIZE (`q3_plum`) |
| `games/shooters_edge/games/q3/client/q3_things.cpp`, `q3_things.hpp` | Quake III Arena `code/cgame/cg_ents.c`, `cg_players.c`, `cg_weapons.c` | CG_Item CG_Missile CG_Player CG_AddPlayerWeapon CG_MachinegunSpinAngle CG_AddPowerupShell (`make_q3_things`) |
| `games/shooters_edge/games/q3/defs/q3_arms.hpp` | Quake III Arena `code/game/g_weapon.c`, `g_missile.c`, `bg_pmove.c`, `bg_lib.c`, `q_math.c` | CalcMuzzlePoint Bullet_Fire ShotgunPattern ShotgunPellet weapon_supershotgun_fire fire_grenade fire_rocket fire_plasma fire_bfg fire_grapple G_BounceMissile SnapVectorTowards weapon_railgun_fire Weapon_LightningFire CheckGauntletAttack MAX_RAIL_HITS MACHINEGUN_SPREAD MACHINEGUN_DAMAGE DEFAULT_SHOTGUN_SPREAD DEFAULT_SHOTGUN_COUNT MISSILE_PRESTEP_TIME meansOfDeath_t rand srand random crandom Q_crandom PerpendicularVector s_quadFactor addTime |
| `games/shooters_edge/games/q3/defs/q3_arms_cases.hpp`, `q3_arms_cases.cpp` | (ours: the cases `porting/parity/q3-arms/` records) | weapons items damage recording oracle |
| `games/shooters_edge/games/q3/defs/q3_body.hpp` | Quake III Arena `code/game/g_combat.c`, `g_items.c`, `g_active.c`, `g_client.c`, `bg_misc.c` | G_Damage CheckArmor ARMOR_PROTECTION G_RadiusDamage g_knockback PMF_TIME_KNOCKBACK DAMAGE_RADIUS DAMAGE_NO_ARMOR DAMAGE_NO_KNOCKBACK DAMAGE_NO_PROTECTION BG_CanItemBeGrabbed BG_PlayerTouchesItem Pickup_Weapon Pickup_Ammo Add_Ammo Pickup_Armor Pickup_Health Pickup_Powerup Pickup_Holdable RESPAWN_ARMOR RESPAWN_HEALTH RESPAWN_AMMO RESPAWN_HOLDABLE RESPAWN_MEGAHEALTH RESPAWN_POWERUP g_weaponRespawn g_weaponTeamRespawn ClientTimerActions ClientSpawn handicap |
| `games/shooters_edge/games/q3/defs/q3_defs.hpp` | Quake III Arena `code/game/bg_public.h`, `q_shared.h`, `surfaceflags.h` | pmtype_t PMF_ weaponstate_t BUTTON_ EF_ entityType_t team_t gametype_t CONTENTS_ MASK_ SURF_ statIndex_t persEnum_t powerup_t holdable_t weapon_t entity_event_t animNumber_t ANIM_TOGGLEBIT |
| `games/shooters_edge/games/q3/defs/q3_figure.cpp`, `q3_figure.hpp` | Quake III Arena `code/cgame/cg_players.c`, `cg_local.h`, `code/game/bg_public.h` | CG_ParseAnimationFile (`read_q3_anim_table`) animNumber_t animation_t (`Q3Clip`, `Q3AnimTable`) lerpFrame_t CG_SetLerpFrameAnimation CG_RunLerpFrame CG_ClearLerpFrame (`Q3PartClock`, `q3_run_part`) CG_SwingAngles CG_PlayerAngles CG_AddPainTwitch (`q3_swing`, `q3_pose_figure`) CG_PlayerAnimation CG_Player (`q3_place_figure`) |
| `games/shooters_edge/games/q3/defs/q3_figure_files.cpp`, `q3_figure_files.hpp` | Quake III Arena `code/cgame/cg_players.c`, `code/renderer/tr_model.c` | CG_RegisterClientModelname CG_FindClientModelFile CG_FindClientHeadFile CG_RegisterClientSkin (`open_q3_figure`, `q3_skin_file_names`, `q3_head_file_names`: the names as lists, tried in order) CG_LoadClientInfo (`open_q3_figure_or_default`) RE_RegisterModel (`open_q3_model`: the coarser files) |
| `games/shooters_edge/games/q3/defs/q3_item_roles.hpp` | (ours: Quake III Arena's `bg_itemlist` classnames by role) | remix item roles |
| `games/shooters_edge/games/q3/defs/q3_items.hpp`, `q3_items.cpp` | Quake III Arena `code/game/bg_misc.c` | gitem_t itemType_t bg_itemlist BG_FindItem BG_FindItemForPowerup BG_FindItemForHoldable BG_FindItemForWeapon |
| `games/shooters_edge/games/q3/defs/q3_move.hpp`, `q3_move.cpp` | Quake III Arena `code/game/bg_pmove.c`, `bg_local.h` | Pmove PmoveSingle PM_UpdateViewAngles PM_Friction PM_Accelerate PM_CmdScale PM_CheckJump PM_CheckWaterJump PM_WaterMove PM_FlyMove PM_AirMove PM_GrappleMove PM_WalkMove PM_DeadMove PM_NoclipMove PM_SetWaterLevel PM_CheckDuck PM_Footsteps PM_WaterEvents PM_Weapon PM_Animate PM_DropTimers PM_CrashLand BG_TouchJumpPad vectoangles pmove_t trap_SnapVector pm_stopspeed pm_accelerate pm_airaccelerate pm_friction OVERCLIP STEPSIZE JUMP_VELOCITY MIN_WALK_NORMAL |
| `games/shooters_edge/games/q3/defs/q3_move_scenarios.hpp`, `q3_move_scenarios.cpp` | (ours: the scenarios `porting/parity/q3-move/` records) | pmove recording oracle |
| `games/shooters_edge/games/q3/defs/q3_move_step.hpp`, `q3_collide.cpp` | Quake III Arena `code/game/bg_slidemove.c`, `bg_pmove.c` | PM_SlideMove PM_StepSlideMove PM_ClipVelocity PM_GroundTrace PM_CorrectAllSolid PM_GroundTraceMissed PM_AddTouchEnt pml_t MAX_CLIP_PLANES |
| `games/shooters_edge/games/q3/defs/q3_state.hpp` | Quake III Arena `code/game/q_shared.h` | usercmd_t trajectory_t trType_t entityState_t playerState_t MAX_STATS MAX_PERSISTANT MAX_POWERUPS MAX_WEAPONS MAX_PS_EVENTS GENTITYNUM_BITS ENTITYNUM_NONE ENTITYNUM_WORLD |
| `games/shooters_edge/games/q3/defs/q3_trajectory.hpp` | Quake III Arena `code/game/bg_misc.c` | BG_EvaluateTrajectory BG_EvaluateTrajectoryDelta TR_STATIONARY TR_INTERPOLATE TR_LINEAR TR_LINEAR_STOP TR_SINE TR_GRAVITY DEFAULT_GRAVITY |
| `games/shooters_edge/games/q3/labs/gpu_q3_figure_stage.cpp`, `gpu_q3_figure_stage.hpp` | Quake III Arena `code/cgame/cg_view.c`, `cg_weapons.c` | CG_OffsetThirdPersonView (`third_person_view`) CG_AddPlayerWeapon CG_MachinegunSpinAngle (the gun on its tag, the barrel at rest) |
| `games/shooters_edge/games/q3/net/q3_delta.cpp` | `quake3/code/qcommon/msg.c` | entityStateFields playerStateFields MSG_WriteDeltaEntity MSG_ReadDeltaEntity MSG_WriteDeltaPlayerstate MSG_ReadDeltaPlayerstate MSG_WriteDeltaUsercmdKey MSG_ReadDeltaUsercmdKey kbitmask FLOAT_INT_BITS |
| `games/shooters_edge/games/rtcw/client/rtcw_event_sounds.cpp` | `rtcw/RTCW-SP/src/cgame/cg_event.c`, `cg_weapons.c`, `cg_draw.c` | CG_EntityEvent's sounds, CG_FireWeapon, CG_RegisterWeapon's sounds, CG_MissileHitWall, CG_MissileHitPlayer, CG_Bullet, CG_PainEvent |
| `games/shooters_edge/games/rtcw/client/rtcw_eye.cpp` | `rtcw/RTCW-SP/src/cgame/cg_view.c`, `cg_playerstate.c`, `cg_draw.c`, `cg_event.c` | CG_OffsetFirstPersonView CG_KickAngles CG_DamageFeedback CG_DamageBlendBlob CG_StartShakeCamera CG_CalcShakeCamera CG_WeaponFireRecoil CG_Concussive CG_RumbleEfx |
| `games/shooters_edge/games/rtcw/client/rtcw_grounds.cpp` | `rtcw/RTCW-MP/src/cgame/cg_predict.c` | CG_TouchTriggerPrediction's objective grounds and the text they show |
| `games/shooters_edge/games/rtcw/client/rtcw_gun_voices.cpp` | `rtcw/RTCW-SP/src/cgame/cg_flamethrower.c`, `cg_weapons.c` | the sounds of CG_FireFlameChunks and CG_UpdateFlamethrowerSounds, the Venom's barrels and the tesla's zaps |
| `games/shooters_edge/games/rtcw/client/rtcw_held.cpp` | `rtcw/RTCW-SP/src/cgame/cg_weapons.c` | CG_ParseWeaponConfig CG_RegisterWeapon CG_WeaponAnimation CG_GetPartFramesFromWeap CG_CalculateWeaponPosition CG_AddPlayerWeapon CG_AddPlayerFoot CG_AddViewWeapon |
| `games/shooters_edge/games/rtcw/client/rtcw_loops_heard.cpp` | `rtcw/RTCW-SP/src/client/snd_dma.c`, `src/cgame/cg_ents.c` | how far S_AddLoopSounds lets a loop carry, a speaker's own range in CG_EntityEffects; alike loops summed is ours |
| `games/shooters_edge/games/rtcw/client/rtcw_match_loading.cpp` | `rtcw/RTCW-MP/src/ui/ui_main.c`, `RTCW-MP/src/cgame/cg_info.c` | UI_DrawConnectScreen, CG_DrawInformation: the level's picture |
| `games/shooters_edge/games/rtcw/client/rtcw_match_screen.cpp` | `rtcw/RTCW-MP/src/cgame/cg_draw.c`, `cg_consolecmds.c` | the crosshair's player, +scores, when scores are asked for, whom CG_TellTarget_f and CG_TellAttacker_f name |
| `games/shooters_edge/games/rtcw/client/rtcw_match_window.cpp` | `rtcw/RTCW-MP/src/cgame/cg_consolecmds.c`, `cg_servercmds.c` | OpenLimboMenu mp_QuickMessage VoiceChat LimboMessage |
| `games/shooters_edge/games/rtcw/client/rtcw_music.cpp` | `rtcw/RTCW-SP/src/client/snd_dma.c`, `cgame/cg_main.c`, `cg_servercmds.c` | S_StartBackgroundTrack S_FadeStreamingSound S_FadeAllSounds S_CheckForQueuedMusic CG_StartMusic CG_QueueMusic |
| `games/shooters_edge/games/rtcw/client/rtcw_night.cpp` | `rtcw/RTCW-SP/src/renderer/tr_main.c`, `tr_light.c`, `cgame/cg_view.c` | RDF_SNOOPERVIEW: the fog and the figures' ambient |
| `games/shooters_edge/games/rtcw/client/rtcw_own_hands.cpp` | `rtcw/RTCW-SP/src/client/cl_input.c`, `cgame/cg_main.c` | kbuttons and the weapon words; cg_autoswitch cg_zoom* cvars |
| `games/shooters_edge/games/rtcw/client/rtcw_own_sounds.cpp` | `rtcw/RTCW-SP/src/cgame/cg_playerstate.c`, `cg_ents.c`, `RTCW-MP/src/cgame/cg_view.c` | the player's own pain, fuse, barrels; the time warnings of a match |
| `games/shooters_edge/games/rtcw/client/rtcw_play_words.cpp` | `rtcw/RTCW-SP/src/server/sv_ccmds.c` | SV_Map_f SV_LoadGame_f SV_SaveGame's words, as lines for the window's server |
| `games/shooters_edge/games/rtcw/client/rtcw_select.cpp` | `rtcw/RTCW-SP/src/cgame/cg_weapons.c`, `cg_ents.c`, `cg_event.c` | CG_NextWeap CG_PrevWeap CG_WeaponBank_f CG_Weapon_f CG_AltWeapon_f CG_LastWeaponUsed_f CG_OutOfAmmoChange CG_FinishWeaponChange CG_DrawWeaponSelect CG_ItemPickup CG_NextItem_f CG_HoldableUsedupChange weapBanks |
| `games/shooters_edge/games/rtcw/client/rtcw_sound_scripts.cpp` | `rtcw/RTCW-SP/src/cgame/cg_sound.c` | CG_SoundParseSounds CG_SoundPlaySoundScript CG_SoundPickOldestRandomSound |
| `games/shooters_edge/games/rtcw/client/rtcw_voices.cpp` | `rtcw/RTCW-MP/src/cgame/cg_servercmds.c` | CG_ParseVoiceChats CG_GetVoiceChat CG_VoiceChatLocal CG_VoiceChat |
| `games/shooters_edge/games/rtcw/client/rtcw_zoom.cpp` | `rtcw/RTCW-SP/src/cgame/cg_view.c`, `cg_weapons.c` | CG_Zoom CG_CalcFov CG_ZoomIn_f CG_ZoomOut_f CG_AdjustZoomVal CG_SetSniperZoom CG_ZoomSway zoomTable |
| `games/shooters_edge/games/rtcw/defs/rtcw_camera_path.cpp` | `rtcw/RTCW-SP/src/splines/splines.cpp`, `splines.h`, `q_parse.cpp` | idCameraDef idCameraPosition idInterpolatedPosition idSplinePosition idSplineList idCameraFOV idCameraEvent getCameraInfo buildCamera |
| `games/shooters_edge/games/rtcw/defs/rtcw_cast_table.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_characters.c`, `ai_cast.h`, `bg_public.h` | aiDefaults AICharacters_t castAttributes_t AIEventSounds_t AITeam_t bbmins bbmaxs SP_ai_* |
| `games/shooters_edge/games/rtcw/defs/rtcw_fire.cpp` | `rtcw/RTCW-SP/src/cgame/cg_flamethrower.c` | the stream's numbers, handed to `genres/shooter/flame_stream.hpp`: CG_FireFlameChunks CG_MoveFlameChunk |
| `games/shooters_edge/games/rtcw/defs/rtcw_scene_watch.cpp` | `rtcw/RTCW-SP/src/cgame/cg_consolecmds.c`, `cg_view.c`, `cg_servercmds.c` | CG_StartCamera CG_StopCamera CG_CalcViewValues CG_Fade |
| `games/shooters_edge/games/rtcw/defs/rtcw_sp_hints.cpp` | `rtcw/RTCW-SP/src/game/g_mover.c`, `bg_public.h` | hintStrings hintType_t |
| `games/shooters_edge/games/rtcw/defs/rtcw_sp_items.cpp` | `rtcw/RTCW-SP/src/game/bg_misc.c`, `bg_public.h` | bg_itemlist gitem_t itemType_t powerup_t holdable_t wkey_t BG_FindItem BG_FindItem2 BG_FindItemForWeapon BG_FindItemForPowerup BG_FindItemForHoldable BG_FindItemForKey BG_FindItemForAmmo |
| `games/shooters_edge/games/rtcw/defs/rtcw_sp_weapons.cpp` | `rtcw/RTCW-SP/src/game/bg_misc.c`, `bg_public.h` | ammoTable weapAlts weapon_t meansOfDeath_t |
| `games/shooters_edge/games/rtcw/hud/rtcw_hud_bars.cpp` | `rtcw/RTCW-SP/src/cgame/cg_weapons.c`, `cg_ents.c` | CG_DrawWeaponSelect CG_DrawHoldableSelect |
| `games/shooters_edge/games/rtcw/hud/rtcw_hud_connection.cpp` | `rtcw/RTCW-MP/src/cgame/cg_draw.c` | CG_DrawLagometer CG_DrawDisconnect: places |
| `games/shooters_edge/games/rtcw/hud/rtcw_hud_corner.cpp` | `rtcw/RTCW-SP/src/cgame/cg_draw.c`, `RTCW-MP/src/cgame/cg_draw.c` | CG_DrawUpperRight: CG_DrawSnapshot CG_DrawFPS CG_DrawTimer |
| `games/shooters_edge/games/rtcw/hud/rtcw_hud_exit.cpp` | `rtcw/RTCW-SP/src/cgame/cg_info.c` | CG_DrawExitStats |
| `games/shooters_edge/games/rtcw/hud/rtcw_hud_file.cpp` | `rtcw/RTCW-SP/src/cgame/cg_newDraw.c`, `cg_main.c` | CG_LoadHudMenu CG_OwnerDraw, the HUD's menu files |
| `games/shooters_edge/games/rtcw/hud/rtcw_hud_items.cpp` | `rtcw/RTCW-SP/src/cgame/cg_newDraw.c` | the owner-drawn HUD items, their values and conditions |
| `games/shooters_edge/games/rtcw/hud/rtcw_hud_screen.cpp` | `rtcw/RTCW-SP/src/cgame/cg_draw.c` | crosshair, reticles, centre and objective prints, screen flashes |
| `games/shooters_edge/games/rtcw/hud/rtcw_key_names.cpp` | `rtcw/RTCW-MP/src/client/cl_keys.c` | keynames_d keynames_f keynames_s keynames_i: which name a key has |
| `games/shooters_edge/games/rtcw/hud/rtcw_language.cpp` | `rtcw/RTCW-MP/src/client/cl_main.c`, `src/cgame/cg_servercmds.c` | CL_InitTranslation CL_TranslateString CG_LocalizeServerCommand |
| `games/shooters_edge/games/rtcw/hud/rtcw_match_board.cpp` | `rtcw/RTCW-MP/src/cgame/cg_scoreboard.c` | WM_DrawObjectives WM_ScoreboardOverlay WM_DrawClientScore |
| `games/shooters_edge/games/rtcw/hud/rtcw_match_deaths.cpp` | `rtcw/RTCW-MP/src/cgame/cg_event.c` | CG_Obituary |
| `games/shooters_edge/games/rtcw/hud/rtcw_match_hud.cpp` | `rtcw/RTCW-MP/src/cgame/cg_draw.c` | compass, team overlay, vote, warmup, limbo message, timers, chat, notify |
| `games/shooters_edge/games/rtcw/hud/rtcw_match_items.cpp` | `rtcw/RTCW-MP/src/cgame/cg_newDraw.c` | the owner-drawn HUD items of a match |
| `games/shooters_edge/games/rtcw/hud/rtcw_match_told.cpp` | `rtcw/RTCW-MP/src/cgame/cg_servercmds.c` | CG_ParseScores CG_ParseTeamInfo CG_ParseWolfinfo CG_AddToTeamChat |
| `games/shooters_edge/games/rtcw/hud/rtcw_words.cpp` | `rtcw/RTCW-SP/src/cgame/cg_main.c`, `ui/ui_shared.c` | CG_LoadPickupNames CG_LoadTranslationStrings CG_translateString |
| `games/shooters_edge/games/rtcw/menu/rtcw_host_page.cpp` | `rtcw/RTCW-MP/src/ui/ui_main.c` | UI_RunMenuScript StartServer, ui_netGametype ui_userTimeLimit |
| `games/shooters_edge/games/rtcw/menu/rtcw_look.cpp`, `rtcw_look_page.cpp` | `rtcw/RTCW-SP/src/ui/ui_shared.c`, `ui_main.c` | the look of the packs' menu pages: fonts, strips, window, rows |
| `games/shooters_edge/games/rtcw/menu/rtcw_match_pages.cpp` | `rtcw/RTCW-MP/src/ui/ui_main.c` | UI_RunMenuScript WM_* limbo picks, wm_quickmessage |
| `games/shooters_edge/games/rtcw/menu/rtcw_menu.cpp` | `rtcw/RTCW-SP/src/ui/ui_main.c` | the pages and rows of the main and level menus |
| `games/shooters_edge/games/rtcw/menu/rtcw_pages.cpp` | `rtcw/RTCW-SP/src/ui/ui_shared.c`, `ui_main.c`, `client/cl_keys.c`, `cgame/cg_event.c` | Script_NotebookShowpage Script_Clipboard _UI_SetActiveMenu UI_DrawMapLevelshot, the keys of a menu |
| `games/shooters_edge/games/rtcw/net/rtcw_ahead.cpp` | `rtcw/RTCW-SP/src/cgame/cg_predict.c` | CG_PredictPlayerState's single-player rules over the kit's run ahead |
| `games/shooters_edge/games/rtcw/net/rtcw_list.cpp` | `rtcw/RTCW-MP/src/client/cl_main.c` | CL_GlobalServers_f CL_ServersResponsePacket CL_ServerStatusResponse |
| `games/shooters_edge/games/rtcw/net/rtcw_match_dedicated.cpp` | `rtcw/RTCW-MP/src/server/sv_ccmds.c`, `game/g_main.c` | SV_Map_f SV_Kick_f SV_Status_f; ExitLevel's nextmap |
| `games/shooters_edge/games/rtcw/net/rtcw_match_roster.cpp` | `rtcw/RTCW-MP/src/game/g_bot.c` | Svcmd_AddBot_f G_CheckMinimumPlayers |
| `games/shooters_edge/games/rtcw/net/rtcw_remote.cpp` | `rtcw/RTCW-SP/src/client/cl_input.c`, `cgame/cg_playerstate.c`, `cg_event.c` | CL_CreateCmd CL_CmdButtons; the player's own events for the choice of weapon |
| `games/shooters_edge/games/rtcw/server/rtcw_body_anims.cpp` | `rtcw/RTCW-SP/src/game/bg_animation.c`, `g_client.c` | BG_AnimScriptEvent BG_AnimScriptAnimation BG_AnimScriptStateChange BG_UpdateConditionValue G_ParseAnimationFiles G_GetModelInfo |
| `games/shooters_edge/games/rtcw/server/rtcw_campaign.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_script_actions.c`, `g_script_actions.c`, `g_main.c`, `ai_cast.c` | AICast_ScriptAction_ChangeLevel AICast_ScriptAction_ObjectiveMet AICast_ScriptAction_ObjectivesNeeded G_ScriptAction_MissionFailed G_ScriptAction_MissionSuccess G_SendMissionStats CheckReloadStatus AICast_AgePlayTime |
| `games/shooters_edge/games/rtcw/server/rtcw_campaign_anims.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_script_actions.c`, `ai_cast_characters.c`, `ai_cast_events.c`, `ai_cast_think.c` | AICast_ScriptAction_PlayAnim AICast_ScriptAction_ClearAnim AICast_ScriptAction_AnimCondition AICast_ScriptAction_ResetScript AIChar_Pain AICast_Die scriptAnimTime |
| `games/shooters_edge/games/rtcw/server/rtcw_campaign_barred.cpp` | `rtcw/RTCW-SP/src/game/ai_cast.c`, `g_mover.c`, `g_target.c`, `botlib/be_aas_entity.c` | G_SetAASBlockingEntity AAS_SetAASBlockingEntity G_BlockThink ClearExplosive Use_Target_Lock |
| `games/shooters_edge/games/rtcw/server/rtcw_campaign_blows.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_func_attack.c` | AIFunc_ZombieMelee AIFunc_WarriorZombieMelee AIFunc_BlackGuardAttack1 AIFunc_Helga_Melee CheckMeleeAttack AIChar_AttackSound |
| `games/shooters_edge/games/rtcw/server/rtcw_campaign_company.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_events.c`, `ai_cast_funcs.c`, `ai_cast.c` | AICast_ProcessActivate AICast_Activate leaderNum MAX_LEADER_DIST AICAST_LEADERDIST_MIN AI_wait_goal |
| `games/shooters_edge/games/rtcw/server/rtcw_campaign_cover.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_funcs.c`, `ai_cast_fight.c`, `ai_cast_sight.c` | AICast_GetTakeCoverPos AIFunc_BattleTakeCover AIFunc_BattleHunt AIFunc_BattleAmbush AICast_VisibleFromPos AICast_CheckAttackAtPos |
| `games/shooters_edge/games/rtcw/server/rtcw_campaign_danger.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_funcs.c`, `ai_cast_fight.c`, `g_active.c`, `g_missile.c` | AIFunc_AvoidDanger AIFunc_AvoidDangerStart AICast_CheckDangerousEntity ClientEndFrame G_RunMissile AICast_UpdateVisibility |
| `games/shooters_edge/games/rtcw/server/rtcw_campaign_doorway.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_events.c`, `ai_cast_funcs.c`, `g_trigger.c` | AICast_AIDoor_Touch AIFunc_DoorMarker AIFunc_DoorMarkerStart trigger_aidoor_stayopen |
| `games/shooters_edge/games/rtcw/server/rtcw_campaign_fight.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_funcs.c`, `ai_cast_fight.c`, `ai_cast_think.c` | AIFunc_Battle AIFunc_BattleStart AIFunc_BattleChase AIFunc_BattleChaseStart AICast_ProcessAttack AICast_AimAtEnemy AICast_CheckAttack AICast_IdleReload AICast_RecordWeaponFire |
| `games/shooters_edge/games/rtcw/server/rtcw_campaign_frame.cpp` | `rtcw/RTCW-SP/src/game/g_script.c`, `g_spawn.c`, `g_main.c`, `g_script_actions.c`, `ai_cast_script_actions.c` | G_Script_ScriptChange G_Script_ScriptEvent G_Script_ScriptRun G_RunThink G_CallSpawn G_ScriptAction_Trigger AICast_ScriptAction_Trigger AICast_ScriptAction_ObjectiveMet |
| `games/shooters_edge/games/rtcw/server/rtcw_campaign_grenade.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_funcs.c`, `ai_cast_fight.c` | AIFunc_GrenadeFlush AIFunc_GrenadeFlushStart AIFunc_GrenadeKick AIFunc_GrenadeKickStart AICast_SafeMissileFire lastGrenadeFlush lastGrenadeKick |
| `games/shooters_edge/games/rtcw/server/rtcw_campaign_guard.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_func_attack.c` | AIFunc_WarriorZombieDefense AIFunc_WarriorZombieDefenseStart AICast_SpecialFunc FL_DEFENSE_GUARD FL_DEFENSE_CROUCH ANIM_COND_CHARGING |
| `games/shooters_edge/games/rtcw/server/rtcw_campaign_harm.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_events.c`, `ai_cast_think.c`, `ai_cast_fight.c` | AICast_Pain AICast_Die AICast_Think AICast_AIDamageOK G_UseTargets |
| `games/shooters_edge/games/rtcw/server/rtcw_campaign_heinrich.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_func_boss1.c`, `ai_cast_funcs.c` | AIFunc_Heinrich_SwordLunge AIFunc_Heinrich_SwordKnockback AIFunc_Heinrich_SwordSideSlash AIFunc_Heinrich_Earthquake AIFunc_Heinrich_MeleeStart AIFunc_Heinrich_RaiseDead AIFunc_Heinrich_SpawnSpiritsStart AICast_Heinrich_Taunt AICast_SpecialFunc |
| `games/shooters_edge/games/rtcw/server/rtcw_campaign_host.hpp` | `rtcw/RTCW-SP/src/game/ai_cast.c`, `ai_cast_script_actions.c`, `g_script_actions.c`, `ai_cast_think.c` | AIChar_AIScript_AlertEntity AICast_ScriptAction_AlertEntity G_ScriptAction_AlertEntity AIFL_WAITINGTOSPAWN |
| `games/shooters_edge/games/rtcw/server/rtcw_campaign_mount.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_funcs.c`, `ai_cast_script_actions.c` | AIFunc_BattleMG42 AIFunc_BattleMG42Start AICast_ScriptAction_Mount AICast_ScriptAction_Unmount AIFL_DISMOUNTING |
| `games/shooters_edge/games/rtcw/server/rtcw_campaign_orders.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_script_actions.c`, `g_items.c` | AICast_ScriptAction_Wait AICast_ScriptAction_Attack AICast_ScriptAction_NoAttack AICast_ScriptAction_SetAmmo AICast_ScriptAction_SetClip AICast_ScriptAction_SelectWeapon AICast_ScriptAction_GiveWeapon AICast_ScriptAction_TakeWeapon AICast_ScriptAction_NoSight AICast_ScriptAction_Sight Add_Ammo |
| `games/shooters_edge/games/rtcw/server/rtcw_campaign_powers.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_func_attack.c`, `ai_cast_func_boss1.c` | AIFunc_ZombieFlameAttack AIFunc_ZombieAttack2 AIFunc_LoperAttack2 AIFunc_LoperAttack3 AIFunc_Helga_SpiritAttack |
| `games/shooters_edge/games/rtcw/server/rtcw_campaign_roll.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_funcs.c` | AIFunc_BattleRoll AIFunc_BattleRollStart AIFunc_Battle AIFL_ROLL_ANIM |
| `games/shooters_edge/games/rtcw/server/rtcw_campaign_scene.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_script_actions.c`, `g_script_actions.c` | AICast_ScriptAction_PlaySound AICast_ScriptAction_FireAtTarget AICast_ScriptAction_GodMode AICast_ScriptAction_FaceTargetAngles AICast_ScriptAction_Teleport AICast_ScriptAction_Attrib AICast_ScriptAction_StateType AICast_ScriptAction_PushAway AICast_ScriptAction_MusicStart G_ScriptAction_PlaySound G_ScriptAction_FaceAngles G_ScriptAction_Halt G_ScriptAction_StopSound |
| `games/shooters_edge/games/rtcw/server/rtcw_campaign_think.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_funcs.c`, `ai_cast_think.c`, `ai_cast_script_actions.c` | AIFunc_Idle AIFunc_IdleStart AIFunc_ChaseGoal AIFunc_ChaseGoalIdle AIFunc_ChaseGoalIdleStart AIFunc_InspectFriendly AIFunc_InspectFriendlyStart AIFunc_InspectBulletImpact AIFunc_InspectAudibleEvent AICast_GetRandomViewAngle AICast_ScriptAction_Headlook |
| `games/shooters_edge/games/rtcw/server/rtcw_campaign_voice.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_characters.c`, `ai_cast_events.c` | aiDefaults soundScripts AICast_Die AICast_Sight AICast_Pain |
| `games/shooters_edge/games/rtcw/server/rtcw_campaign_way.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_funcs.c`, `ai_cast_think.c`, `ai_cast_script_actions.c` | AIFunc_ChaseGoal AICast_MoveToPos AICast_Blocked AICast_EvaluatePmove AICast_ScriptAction_NoAvoid AICast_ScriptAction_Avoid |
| `games/shooters_edge/games/rtcw/server/rtcw_cast.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_characters.c`, `ai_cast.c`, `ai_cast_script.c` | AIChar_spawn AICast_DelayedSpawnCast AICast_CreateCharacter AICast_CheckLevelAttributes AIChar_SetBBox |
| `games/shooters_edge/games/rtcw/server/rtcw_cast_arms.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_fight.c`, `g_weapon.c` | AICast_WeaponRange AICast_WeaponUsable AICast_GotEnoughAmmoForWeapon AICast_ChooseWeapon Fill_Clip |
| `games/shooters_edge/games/rtcw/server/rtcw_cast_block.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_think.c`, `ai_cast_funcs.c` | AICast_Blocked AICast_GetAvoid AICast_PredictMovement AICast_EvaluatePmove AICast_SameTeam AIFunc_Idle AIFunc_ChaseGoal AIFunc_ChaseGoalIdle |
| `games/shooters_edge/games/rtcw/server/rtcw_cast_cover.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_funcs.c` | AIFunc_BattleHunt AIFunc_BattleTakeCover chase_marker |
| `games/shooters_edge/games/rtcw/server/rtcw_cast_danger.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_fight.c`, `g_active.c`, `ai_cast_sight.c` | AICast_CheckDangerousEntity ClientEndFrame DANGER_CLIENTAIM DANGER_FLAMES DANGER_MISSILE |
| `games/shooters_edge/games/rtcw/server/rtcw_cast_fight.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_fight.c`, `ai_cast_think.c`, `ai_cast_funcs.c` | AICast_Aggression AICast_WantsToChase AICast_WantsToTakeCover AICast_WantToRetreat AICast_GetAccuracy AICast_CheckAttack_real AICast_AimAtEnemy AICast_WeaponSway AICast_StopAndAttack |
| `games/shooters_edge/games/rtcw/server/rtcw_cast_hands.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_think.c`, `botai/ai_main.c` | AICast_ChangeViewAngles AICast_InputToUserCommand AICast_UpdateInput BotChangeViewAngle |
| `games/shooters_edge/games/rtcw/server/rtcw_cast_harm.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_events.c`, `ai_cast_think.c`, `g_combat.c` | AICast_Die TossClientItems GibEntity rebirthTime secondDeadTime |
| `games/shooters_edge/games/rtcw/server/rtcw_cast_hear.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_fight.c`, `ai_cast_funcs.c` | AICast_ProcessBullet AICast_AudibleEvent AIFunc_InspectBulletImpact AIFunc_InspectBulletImpactStart AIFunc_InspectAudibleEvent AIFunc_InspectAudibleEventStart |
| `games/shooters_edge/games/rtcw/server/rtcw_cast_idle.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_funcs.c`, `ai_cast_think.c` | AIFunc_Idle AIFunc_IdleStart AIFunc_InspectFriendly AIFunc_InspectFriendlyStart AICast_GetRandomViewAngle |
| `games/shooters_edge/games/rtcw/server/rtcw_cast_join.cpp` | `rtcw/RTCW-SP/src/game/ai_cast.c`, `ai_cast_characters.c`, `g_client.c` | AICast_DelayedSpawnCast AIChar_spawn AICast_CreateCharacter AICast_AddCastToGame ClientSpawn |
| `games/shooters_edge/games/rtcw/server/rtcw_cast_mood.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_fight.c`, `ai_cast_think.c`, `ai_cast_funcs.c` | AICast_StateChange AICast_ScanForEnemies AICast_EntityVisible AICast_QueryEnemy AICast_QueryThink AIFunc_Idle |
| `games/shooters_edge/games/rtcw/server/rtcw_cast_move.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_funcs.c`, `ai_cast_script_actions.c`, `ai_cast_think.c`, `botai/ai_dmq3.c` | AICast_MoveToPos AICast_SpeedScaleForDistance AIFunc_ChaseGoal AIFunc_ChaseGoalStart AIFunc_IdleStart AICast_ScriptAction_GotoMarker AICast_ScriptAction_WalkToMarker AICast_ScriptAction_CrouchToMarker AICast_ScriptAction_GotoCast AICast_ScriptAction_WalkToCast AICast_ScriptAction_CrouchToCast AICast_ScriptAction_FollowCast AIFunc_ChaseGoalIdle AIFunc_ChaseGoalIdleStart AICast_FindEntityForName BotSetupForMovement BotPointAreaNum |
| `games/shooters_edge/games/rtcw/server/rtcw_cast_pain.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_characters.c` | AIChar_Pain damageQuota damageQuotaTime |
| `games/shooters_edge/games/rtcw/server/rtcw_cast_run.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_funcs.c`, `ai_cast_think.c` | AIFunc_ChaseGoal AICast_PredictMovement |
| `games/shooters_edge/games/rtcw/server/rtcw_cast_seen.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_sight.c`, `ai_cast_events.c` | AICast_UpdateVisibility AICast_UpdateNonVisibility AICast_Sight |
| `games/shooters_edge/games/rtcw/server/rtcw_cast_sight.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_sight.c` | AICast_InFieldOfVision AICast_VisibleFromPos AICast_CheckVisibility aiStateFovScales |
| `games/shooters_edge/games/rtcw/server/rtcw_cast_watch.cpp` | `rtcw/RTCW-SP/src/game/ai_cast_sight.c`, `ai_cast_think.c` | AICast_SightUpdate AICast_UpdateVisibility AICast_StartFrame |
| `games/shooters_edge/games/rtcw/server/rtcw_game_camera.cpp` | `rtcw/RTCW-SP/src/game/g_cmds.c`, `g_active.c`, `ai_cast_script_actions.c` | Cmd_StartCamera_f Cmd_StopCamera_f Cmd_SetCameraOrigin_f Cmd_InterruptCamera_f ScriptStartCam g_camEnt |
| `games/shooters_edge/games/rtcw/server/rtcw_game_fires.cpp` | `rtcw/RTCW-SP/src/cgame/cg_flamethrower.c`, `cg_weapons.c` | whom fire and lightning reach: CG_FlameDamage CG_Tesla |
| `games/shooters_edge/games/rtcw/server/rtcw_game_hints.cpp` | `rtcw/RTCW-SP/src/game/g_main.c` | G_CheckForCursorHints G_canStealthStab CalcMuzzlePointForActivate |
| `games/shooters_edge/games/rtcw/server/rtcw_game_mounted.cpp` | `rtcw/RTCW-SP/src/game/g_misc.c`, `g_cmds.c` | mg42_touch mg42_track mg42_think mg42_use mg42_die mg42_spawn SP_mg42 Fire_Lead clamp_playerbehindgun clamp_hweapontofirearc Cmd_Activate_f |
| `games/shooters_edge/games/rtcw/server/rtcw_game_swaps.cpp` | `rtcw/RTCW-SP/src/game/g_utils.c` | AddRemap BuildShaderStateConfig G_UseTargets' shader part |
| `games/shooters_edge/games/rtcw/server/rtcw_match_flames.cpp` | `rtcw/RTCW-MP/src/game/g_weapon.c`, `g_missile.c` | Weapon_FlamethrowerFire fire_flamechunk G_RunFlamechunk G_BurnMeGood |
| `games/shooters_edge/games/rtcw/server/rtcw_match_mounted.cpp` | `rtcw/RTCW-MP/src/game/g_misc.c`, `g_cmds.c`, `g_weapon.c` | mg42_think mg42_fire mg42_die clamp_playerbehindgun, the repair of the pliers |
| `games/shooters_edge/games/rtcw/server/rtcw_missile_path.cpp` | `rtcw/RTCW-SP/src/game/g_missile.c`, `g_weapon.c` | G_PredictMissile G_PredictBounceMissile G_BounceMissile G_RunMissile fire_grenade weapon_grenadelauncher_fire CalcMuzzlePoint |
| `games/shooters_edge/games/rtcw/server/rtcw_opening.cpp` | `rtcw/RTCW-SP/src/game/g_main.c`, `ai_cast.c`, `g_active.c`, `g_client.c` | CheckReloadStatus AICast_CheckLoadGame AICast_CastScriptThink ClientThink_real playerstart autosave |
| `games/shooters_edge/games/rtcw/server/rtcw_passage.cpp` | `rtcw/RTCW-SP/src/game/g_save.c`, `ai_cast_script_actions.c`, `g_script_actions.c` | G_SavePersistant G_LoadPersistant AICast_ScriptAction_ChangeLevel AICast_ScriptAction_MissionFailed CS_SCREENFADE |
| `games/shooters_edge/games/rtcw/server/rtcw_save.cpp` | `rtcw/RTCW-SP/src/game/g_save.c` | G_SaveGame G_LoadGame WriteEntity ReadEntity WriteClient ReadClient WriteCastState ReadCastState |
| `games/shooters_edge/games/rtcw/server/rtcw_script.cpp` | `rtcw/RTCW-SP/src/game/g_script.c`, `ai_cast_script.c`, `ai_cast.c` | gScriptActions gScriptEvents G_Script_ScriptParse scriptActions scriptEvents AICast_ScriptParse AICast_CheckLevelAttributes castAttributeStrings animStateStr |
| `games/shooters_edge/games/rtcw/server/rtcw_script_entity.cpp` | `rtcw/RTCW-SP/src/game/g_script_actions.c`, `botai/ai_main.c` | G_ScriptAction_GotoMarker G_ScriptAction_Trigger G_ScriptAction_PlaySound G_ScriptAction_Music* G_ScriptAction_PlayAnim G_ScriptAction_AlertEntity G_ScriptAction_MissionFailed G_ScriptAction_MissionSuccess G_ScriptAction_Print G_ScriptAction_FaceAngles G_ScriptAction_TagConnect G_ScriptAction_StartCam G_ScriptAction_SetHealth AICast_FindEntityForName AngleDifference |
| `games/shooters_edge/games/rtcw/server/rtcw_script_mover.cpp` | `rtcw/RTCW-SP/src/game/g_script_actions.c`, `g_mover.c` | G_ScriptAction_GotoMarker InitMover SetMoverState AngleDifference |
| `games/shooters_edge/games/rtcw/server/rtcw_script_run.cpp` | `rtcw/RTCW-SP/src/game/g_script.c`, `g_script_actions.c`, `ai_cast_script.c`, `ai_cast_script_actions.c` | G_Script_EventMatch_StringEqual G_Script_EventMatch_IntInRange AICast_EventMatch_StringEqual G_ScriptAction_Accum AICast_ScriptAction_Accum |
| `games/shooters_edge/games/rtcw/server/rtcw_script_run.hpp` | `rtcw/RTCW-SP/src/game/g_script.c`, `g_script_actions.c`, `ai_cast_script.c`, `ai_cast_script_actions.c`, `g_main.c` | G_Script_ScriptRun G_Script_ScriptEvent G_Script_ScriptChange AICast_ScriptRun AICast_ScriptEvent AICast_ScriptChange G_ScriptAction_Trigger AICast_ScriptAction_Trigger G_ScriptAction_Wait G_ScriptAction_ResetScript G_ScriptAction_BackupScript G_ScriptAction_RestoreScript scriptStatusCurrent G_RunThink |
| `games/shooters_edge/games/rtcw/server/rtcw_spawn.cpp` | `rtcw/RTCW-SP/src/game/g_spawn.c`, `g_misc.c`, `g_mover.c`, `g_items.c` | spawns fields G_ParseField G_SpawnString G_NewString G_CallSpawn G_SpawnGEntityFromSpawnVars SP_worldspawn G_SpawnEntitiesFromString SP_info_null SP_light |
| `games/shooters_edge/server/messages.cpp` | `porting/shooters-edge/builtins.md` (clean room) | MSG_BROADCAST MSG_ONE MSG_ALL MSG_INIT MSG_MULTICAST multicast MULTICAST_* (§ The standard numbers) |
| `games/shooters_edge/sim/qvm_program.cpp` | `porting/shooters-edge/qvm.md` (clean room) | the game data block, reference mode, the exports, the records mirrored to the loop (§ 3, § 5) |
| `genres/racing/records.hpp` | `oss-game-framework/src/racing/records.ts` | splitGap noteRecord |
| `genres/racing/standings.hpp` | `oss-game-framework/src/racing/standings.ts` | legProgress fieldOrder placeAmong |
| `genres/racing/tape.cpp` | `oss-game-framework/src/racing/tape.ts` | encodeStream decodeStream |
| `genres/racing/tape.hpp` | `oss-game-framework/src/racing/tape.ts` | snapAxis ControlTape |
| `genres/shooter/antilag.cpp` | `porting/shooters-edge/protocol.md` (clean room) | sv_antilag the antilag ring and target time (§ Lag compensation) |
| `kits/bsp/app/grid_light.cpp`, `grid_light.hpp` | Quake III Arena `code/renderer/tr_light.c`, `tr_shade_calc.c` | R_SetupEntityLightingGrid (`grid_light`: the eight samples weighed, the samples in solid passed over) R_SetupEntityLighting (`entity_light`: the ambient floor, the light turned into the model's axes) RB_CalcDiffuseColor (`lit_colour`) |
| `kits/bsp/app/material_draw.cpp`, `material_draw.hpp`, `material.wgsl` | Quake III Arena `code/renderer/tr_shade.c`, `tr_backend.c`, `tr_sky.c`, `tr_init.c` | RB_StageIteratorGeneric and RB_IterateStagesGeneric as a draw a stage (`prepare_material_draw`), GL_State's blend, depth and cull bits as pipeline states (`state_of`, `add_pipeline`), RB_FogPass (`fog_state`, `fill_fog_pass`), RB_StageIteratorSky DrawSkyBox FillCloudBox (`stage_sky_face`), R_SetupProjection's frustum (`material_clip_rows`), RB_TakeScreenshot's gamma table (`display_frame`) |
| `kits/bsp/app/material_light.cpp`, `material_light.hpp` | Quake III Arena `code/renderer/tr_world.c`, `tr_light.c`, `tr_shade.c`, `tr_image.c`, `tr_bsp.c` | R_RecursiveWorldNode's split of the light bits and R_AddWorldSurface's first-leaf claim with R_DlightFace, R_DlightGrid and R_DlightTrisurf (`walk_world_lights`, `reaching`), R_DlightBmodel and R_AddBrushModelSurfaces (`mark_model_lights`), R_CullSurface (`turned_away`), R_CreateDlightImage (`light_picture`), ProjectDlightTexture (`fill_light_pass` in material_scene.cpp and material.wgsl's `light` branch; the per-triangle clip test is left out, it draws nothing), the stage iterators' dlight tests (`takes_moving_lights`); the surfaces' stored bits are `LightMemory`; R_SetupEntityLighting's dlight loop is `grid_light.cpp`'s `entity_light` |
| `kits/bsp/app/material_over.cpp`, `material_over.hpp`, `material_white.wgsl` | Quake III Arena `code/renderer/tr_shade.c`, `tr_sky.c`, `tr_main.c` | No routine of the reference: its stages (RB_StageIteratorGeneric's blends, the sky box and cloud layers of RB_StageIteratorSky, the fog pass of RB_FogPass, the mirror's and the portal's view of R_MirrorViewBySurface) played over a frame that keeps light, drawn by another renderer: each blend as light or a factor (`over_parts`), the frame's own projection for map units (`frame_clip_rows`), the view through a portal as a second view of that renderer (`over_portal`, `portal_frame`) |
| `kits/bsp/app/material_portal.cpp`, `material_portal.hpp` | Quake III Arena `code/renderer/tr_main.c`, `code/game/g_misc.c`, `code/cgame/cg_ents.c` | R_MirrorViewBySurface (`portal_view`), SurfIsOffscreen (`portal_seen`), R_GetPortalOrientations R_MirrorPoint R_MirrorVector (`place_at`, `through`), PerpendicularVector (`across`), RotatePointAroundVector (`turned_about`); the game's half (SP_misc_portal_surface, SP_misc_portal_camera, CG_Portal) is the lab's `portals_of` until the game's module stands them |
| `kits/bsp/app/material_scene.cpp`, `material_scene.hpp` | Quake III Arena `code/renderer/tr_image.c`, `tr_bsp.c`, `tr_shade.c`, `tr_shade_calc.c`, `tr_sky.c`, `tr_main.c` | Upload32 ResampleTexture R_MipMap (`prepare_picture`, `resample`, `halve`) R_ColorShiftLightingBytes (`lift_light`) R_CreateDefaultImage (`stand_in_picture`) R_AddDrawSurf's order (the runs' key) ComputeColors and the RB_Calc colour and alpha routines (`fill_colour`) ComputeTexCoords and the RB_CalcTexCoords moves (`fill_layer`, turbulence and the environment in `material.wgsl`) the wave tables (`table_step`, `sine_step`, `wave_value`) ClipSkyPolygon AddSkyPolygon (`sky_faces`, `keep_inside`, `into_face`) MakeSkyVec (`sky_direction`) R_InitSkyTexCoords (`cloud_coords`) R_LoadFogs RB_CalcFogTexCoords R_FogFactor R_CreateFogImage (`SceneFog`, `fog_on_frame`, `fog_factor`, `fog_picture`) RB_CalcModulateColorsByFog (the record's `fade`) RB_DeformTessGeometry's wave, move and bulge (`fill_deforms`, applied in `material.wgsl`) AutospriteDeform Autosprite2Deform RB_AddQuadStampExt (`sprite_quad`, `sprite_faces`) |
| `kits/bsp/crossing.hpp` | Quake III Arena `code/qcommon/cm_trace.c`, `cm_patch.c`; Quake II `qcommon/cmodel.c` | one plane against a move, written once for CM_TraceThroughBrush, CM_ClipBoxToBrush and CM_CheckFacetPlane (`crossing`, `pass_solid`); the tree's split of CM_TraceThroughTree and CM_RecursiveHullCheck as pieces on a stack (`cut`, `walk_pieces`); BoxOnPlaneSide for a standing box (`sides_of`) |
| `kits/bsp/jpeg.cpp`, `jpeg.hpp` | Quake III Arena `code/jpeg-6/` (`jdmarker.c`, `jdhuff.c`, `jddctmgr.c`, `jidctflt.c`, `jdsample.c`, `jdcolor.c`), `code/renderer/tr_image.c` | LoadJPG as the game configures the library: jpeg_idct_float with the multipliers of start_pass (`unfold`, `scale_of`), range_limit as `sample_of`, h2v1_fancy_upsample and h2v2_fancy_upsample as `spread`, ycc_rgb_convert; decode_mcu and the marker reader as `Codes`, `Bits`, `read_scan`. Parity: `porting/parity/q3-pictures/` |
| `kits/bsp/mark_cut.cpp`, `mark_cut.hpp` | Quake III Arena `code/renderer/tr_marks.c` | R_MarkFragments R_BoxSurfaces_r R_ChopPolyBehindPlane R_AddMarkFragments MARKER_OFFSET (`cut_mark`, `mark_square`, `MarkRules`) |
| `kits/bsp/material.cpp`, `material.hpp` | Quake III Arena `code/renderer/tr_shader.c`, `tr_local.h` | ParseShader (`kGeneralWords`: `sun`, `deform`, `surface_word`, `fog`, `sky`, `cull`, `sort`) ParseStage (`kStageWords`: `map`, `anim_map`, `video_map`, `blend_func`, `rgb_gen`, `alpha_gen`, `tc_gen`, `tc_mod`) ParseDeform ParseSkyParms ParseSurfaceParm (infoParms as `kSurfaceWords`) ParseWaveForm (`wave_of`) ParseTexMod (`move_of`) NameToSrcBlendMode NameToDstBlendMode NameToAFunc NameToGenFunc FinishShader CollapseMultitexture (`join_first_two`) ComputeStageIteratorFunc (not carried) ScanAndLoadShaderFiles FindShaderInShaderText (`read_materials`) R_FindShader's implicit forms (`plain_material`) shader_t shaderStage_t textureBundle_t texModInfo_t waveForm_t deformStage_t. Parity: `porting/parity/q3-materials/` R_FindShader finishing a script ParseShader stopped in, as RE_RegisterSkin takes it (`MaterialBook::find_part_read`; `Unread::part_read` in `app/material_scene.cpp`) |
| `kits/bsp/material_face.cpp`, `material_face.hpp` | Quake III Arena `code/renderer/tr_shader.c`, `tr_shade.c` | No routine of the reference: what its stage loop (RB_StageIteratorGeneric over a shader's stages, CollapseMultitexture's joined pair) comes to for a renderer of one picture a surface. Read for which stage paints (blend factors as over, multiplied, by alpha, added), what an alpha test keeps, and which stages take the lightmap or the vertex colours (`material_face`, `face_picture`, `material_pictures`). |
| `kits/bsp/material_lex.cpp`, `material_lex.hpp` | Quake III Arena `code/game/q_shared.c` | COM_Compress (`ScriptText::add`) COM_ParseExt SkipWhitespace (`Cursor::word`) SkipRestOfLine (`skip_line`) SkipBracedSection (`skip_block`) MAX_TOKEN_CHARS (`kLongestWord`) |
| `kits/bsp/patch_clip.hpp` | Quake III Arena `code/qcommon/cm_trace.c`, `cm_patch.c` | CM_TraceThroughPatchCollide CM_TracePointThroughPatchCollide CM_PositionTestInPatchCollide (a facet met plane by plane through `crossing.hpp`; the rules as a parameter: centred or by corner, the stop) |
| `kits/bsp/patch_mesh.cpp` | Quake III Arena `code/renderer/tr_curve.c`, `tr_bsp.c`, `tr_surface.c` | R_SubdividePatchToGrid (the grid as lists of lines: `cut` with a mark a line in place of the error table, `turned`, `onto_curve`) LerpDrawVert (`mean`) PutPointsOnCurve MakeMeshNormals (`normals`, `closes`, `moved`) the flip for long strips; RB_SurfaceGrid's two triangles a cell (`patch_mesh_indices`, wound our way); ParseMesh's group centre and radius (in `read_v46.cpp`). Not carried yet: R_StitchAllPatches, R_FixSharedVertexLodError, the draw-time choice of lines |
| `kits/bsp/patch_seams.cpp`, `patch_seams.hpp` | Quake III Arena `code/renderer/tr_bsp.c`, `tr_curve.c`, `tr_surface.c` | R_StitchAllPatches R_TryStitchingPatch R_StitchPatches (`close_patch_seams`, `close_one`: the four borders as one record, one loop over pairs) R_MergedWidthPoints R_MergedHeightPoints (`folded`) R_GridInsertColumn R_GridInsertRow (`patch_mesh_insert` in `patch_mesh.cpp`) R_FixSharedVertexLodError R_FixSharedVertexLodError_r (`share_patch_detail`, `share_one`) RB_SurfaceGrid LodErrorForVolume (`patch_columns`, `run_drawn` in `app/material_scene.cpp`; `patch_mesh_indices`); `code/renderer/tr_world.c` R_MarkLeaves R_RecursiveWorldNode R_CullSurface (`run_drawn`, `SceneSight`, `sight_of` in `app/material_draw.cpp`, over `potentially_visible`) R_MovePatchSurfacesToHunk (rows never thinned) |
| `kits/bsp/patch_solid.cpp` | Quake III Arena `code/qcommon/cm_patch.c`, `cm_polylib.c` | CM_GeneratePatchCollide (the grid as lists of lines, never transposed in place: `flatten`, `drop_repeats`, `turned`) CM_PatchCollideFromGrid (`cut_cell` over the `kAcross` table) CM_FindPlane CM_EdgePlaneNum CM_SetBorderInward CM_AddFacetBevels CM_ValidateFacet (one `outline` for both) BaseWindingForPlane ChopWindingInPlace (`whole_plane`, `trim`) |
| `kits/bsp/patch_solid.hpp` | Quake III Arena `code/qcommon/cm_patch.h` | patchCollide_t patchPlane_t facet_t SUBDIVIDE_DISTANCE MAX_FACETS MAX_PATCH_PLANES |
| `kits/bsp/trace_q3.cpp` | Quake III Arena `code/qcommon/cm_trace.c`, `cm_test.c`, `cm_load.c` | CM_Trace CM_TraceThroughTree CM_TraceThroughLeaf CM_TraceThroughBrush CM_PositionTest CM_TestInLeaf CM_TestBoxInBrush CM_BoxLeafnums CM_PointContents CMod_LoadBrushes CM_BoundBrush SURFACE_CLIP_EPSILON |
| `kits/gen3/aas.cpp` | `quake3/code/botlib/be_aas_file.c`, `be_aas_sample.c` | AAS_LoadAASFile AAS_WriteAASFile AAS_DData AAS_PointAreaNum |
| `kits/gen3/aas_detours.cpp` | `quake3/code/botlib/be_aas_routealt.c` | AAS_AlternativeRouteGoals AAS_AltRoutingFloodCluster_r |
| `kits/gen3/aas_move.cpp` | `quake3/code/botlib/be_aas_move.c` | AAS_PredictClientMovement AAS_ClientMovementPrediction AAS_OnGround AAS_AgainstLadder AAS_Swimming AAS_JumpReachRunStart AAS_WeaponJumpZVelocity AAS_HorizontalVelocityForJump AAS_DropToFloor |
| `kits/gen3/aas_route.cpp` | `quake3/code/botlib/be_aas_route.c` | AAS_AreaTravelTimeToGoalArea AAS_UpdateAreaRoutingCache AAS_UpdatePortalRoutingCache AAS_TravelFlagForType AAS_AreaTravelTime AAS_EnableRoutingArea |
| `kits/gen3/aas_sample.cpp` | `quake3/code/botlib/be_aas_sample.c` | AAS_TraceClientBBox AAS_TraceAreas AAS_LinkEntityClientBBox AAS_BBoxAreas AAS_InsideFace AAS_AreaGroundFace AAS_TraceEndFace AAS_PointPresenceType AAS_PresenceTypeBoundingBox |
| `kits/gen3/adaptive.cpp` | `quake3/code/qcommon/huffman.c`; `porting/shooters-edge/q3-wire.md` | Huff_Compress Huff_Decompress Huff_addRef Huff_transmit Huff_Receive |
| `kits/gen3/app/model_meshes.cpp`, `model_meshes.hpp` (the figure: `games/shooters_edge/games/q3/client/q3_model_meshes.cpp`) | Quake III Arena `code/renderer/tr_mesh.c`, `tr_model.c`, `code/cgame/cg_players.c` | R_AddMD3Surfaces (`model_look`: a surface's material by the skin file or the model's own; `add_model`) R_ComputeLOD ProjectRadius (`model_detail_level` over `morph::detail_level`) CG_Player (`add_q3_figure`, the game's: three parts, one light); R_AddMD3Surfaces' fog pick over R_ComputeFogNum (`fog_around` in `material_scene.cpp`, by the frame's `middle` and `radius`), its default shader for a surface the skin leaves out, and a level a view (`add_model_by_eye`) |
| `kits/gen3/bits.cpp` | `quake3/code/qcommon/msg.c`, `huffman.c`; `porting/shooters-edge/q3-wire.md` | MSG_WriteBits MSG_ReadBits MSG_WriteString MSG_ReadBigString msg_hData Huff_offsetTransmit Huff_offsetReceive |
| `kits/gen3/browse.cpp` | `quake3/code/server/sv_main.c` | SVC_Info SVC_Status SV_MasterHeartbeat HEARTBEAT_GAME |
| `kits/gen3/brush_collide_impl.hpp` | `quake3/code/qcommon/cm_test.c`, `cm_trace.c` | CM_TransformedBoxTrace CM_TransformedPointContents CM_ModelBounds |
| `kits/gen3/channel.cpp` | `quake3/code/qcommon/net_chan.c`, `client/cl_net_chan.c`, `server/sv_net_chan.c` | Netchan_Transmit Netchan_TransmitNextFragment Netchan_Process FRAGMENT_SIZE CL_Netchan_Encode SV_Netchan_Encode CL_Netchan_Decode SV_Netchan_Decode |
| `kits/gen3/client_end_impl.hpp` | `quake3/code/client/cl_main.c`, `cl_input.c`, `cl_parse.c`, `cl_cgame.c`; `porting/shooters-edge/q3-wire.md` | CL_CheckForResend CL_ConnectionlessPacket CL_WritePacket CL_CreateNewCommands CL_AddReliableCommand CL_GetServerCommand CL_ConfigstringModified CL_DisconnectPacket cl_packetdup cl_maxpackets |
| `kits/gen3/client_message.cpp` | `quake3/code/client/cl_input.c`, `server/sv_client.c`, `qcommon/msg.c` | CL_WritePacket SV_ExecuteClientMessage SV_UserMove MSG_WriteDeltaUsercmdKey clc_move clc_moveNoDelta clc_clientCommand MSG_HashKey |
| `kits/gen3/delta.cpp` | `quake3/code/qcommon/msg.c` | MSG_WriteDeltaEntity MSG_ReadDeltaEntity MSG_WriteDeltaKey MSG_ReadDeltaKey FLOAT_INT_BITS FLOAT_INT_BIAS |
| `kits/gen3/demo_file.cpp`, `demo_file_impl.hpp` | `quake3/code/client/cl_main.c`; `porting/shooters-edge/q3-wire.md` | CL_Record_f CL_WriteDemoMessage CL_ReadDemoMessage demo dm_68 |
| `kits/gen3/map_line.hpp` | `quake3/code/server/sv_ccmds.c` | SV_Map_f |
| `kits/gen3/masters.cpp` | `quake3/code/server/sv_main.c` | SV_MasterHeartbeat SV_Heartbeat_f |
| `kits/gen3/match_log.cpp` | `quake3/code/game/g_main.c` | G_LogPrintf G_InitGame g_log g_logSync |
| `kits/gen3/oob.cpp` | `quake3/code/qcommon/net_chan.c`, `common.c`, `client/cl_main.c`, `server/sv_main.c`, `sv_client.c` | NET_OutOfBandPrint NET_OutOfBandData SV_ConnectionlessPacket getchallenge challengeResponse connect connectResponse Info_ValueForKey Info_SetValueForKey |
| `kits/gen3/roq.cpp`, `roq.hpp`; `games/shooters_edge/client/content/cinematic.cpp` (a `.roq` in the chain) | Quake III Arena `code/client/cl_cin.c` | the chunk walk of RoQInterrupt, decodeCodeBook, blitVQQuad32fs (the code words and the block order of setupQuad and recurseQuad), RoQPrepMcomp (the motion byte and the drift), ROQ_GenYUVTables and yuv_to_rgb24, the RllDecode sound steps; ours decodes to whole RGBA pages and has none of its buffers, tables of pointers or streaming |
| `kits/gen3/server_desk.hpp` | `quake3/code/server/sv_ccmds.c` | SV_Status_f SV_Kick_f SV_KickNum_f SV_ConSay_f SV_Serverinfo_f SV_Systeminfo_f SV_DumpUser_f SV_KillServer_f |
| `kits/gen3/server_end_impl.hpp` | `quake3/code/server/sv_client.c`, `sv_snapshot.c`, `sv_main.c`, `sv_init.c`; `porting/shooters-edge/q3-wire.md` | SV_GetChallenge SV_DirectConnect SV_SendClientGameState SV_ExecuteClientMessage SV_UserMove SV_ClientCommand SV_UpdateServerCommandsToClient SV_WriteSnapshotToClient SV_SendClientSnapshot SV_RateMsec SV_AddServerCommand SV_SetConfigstring SV_DropClient SV_CheckTimeouts SV_SpawnServer SV_MapRestart_f |
| `kits/gen3/server_message_impl.hpp` | `quake3/code/client/cl_parse.c`, `server/sv_snapshot.c`, `server/sv_client.c` | CL_ParseServerMessage CL_ParseGamestate CL_ParseSnapshot CL_ParsePacketEntities CL_DeltaEntity CL_ParseCommandString SV_WriteSnapshotToClient SV_EmitPacketEntities SV_SendClientGameState svc_snapshot svc_gamestate |
| `kits/gen3/server_settings.cpp` | `quake3/code/server/sv_init.c` | SV_Init |
| `kits/gen3/sight.cpp` | `quake3/code/qcommon/cm_test.c`, `server/sv_snapshot.c` | CM_AdjustAreaPortalState CM_FloodAreaConnections CM_AreasConnected CM_WriteAreaBits SV_AddEntitiesVisibleFromPoint |
| `kits/gen3/space_impl.hpp` | `quake3/code/server/sv_world.c` | SV_CreateworldSector SV_LinkEntity SV_UnlinkEntity SV_AreaEntities SV_Trace SV_ClipMoveToEntities SV_ClipToEntity SV_PointContents SV_ClipHandleForEntity CM_TransformedBoxTrace |
| `kits/morph/blend.cpp`, `blend.hpp` | Quake III Arena `code/renderer/tr_surface.c`, `tr_mesh.c`, `code/game/q_math.c` | LerpMeshVertexes RB_SurfaceMesh (`blend_frames`) RadiusFromBounds (`frame_reach`) R_ComputeLOD ProjectRadius (`detail_level`) |
| `kits/morph/read.cpp` (the third family), `write.cpp`, `model.hpp` | Quake III Arena `code/renderer/tr_model.c`, `code/qcommon/qfiles.h` | R_LoadMD3 md3Header_t md3Frame_t md3Tag_t md3Surface_t md3Shader_t md3XyzNormal_t MD3_XYZ_SCALE (`read_model3`, `write_model3`, `unpack_normal`, `pack_normal`) |
| `kits/morph/skin_file.cpp`, `skin_file.hpp` | Quake III Arena `code/renderer/tr_image.c` | RE_RegisterSkin CommaParse (`read_skin_file`, `surface_material`) |
| `kits/morph/tags.cpp`, `tags.hpp` | Quake III Arena `code/renderer/tr_model.c`, `code/cgame/cg_ents.c` | R_LerpTag R_GetTag (`tag_between`, `tag_index`) CG_PositionEntityOnTag CG_PositionRotatedEntityOnTag (`hung_on`) |
| `kits/quakec/entity_text.cpp` | `porting/shooters-edge/builtins.md` (clean room) | the map entity keys the engine handles: angle light _-prefixed keys, typed values, spawnflags inhibit (§ Map entity keys handled by the engine) |
| `kits/quakec/qvm.cpp` | `porting/shooters-edge/qvm.md` (clean room) | the module file and its header, the memory image, the 60 opcodes, the calling convention, system calls and re-entry, the verifier's load-time checks, the CRC-16 a server reports (§ 1, § 2) |
| `kits/quakec/stdlib.cpp` | `porting/shooters-edge/builtins.md` (clean room) | random normalize vlen vectoyaw vectoangles ftos vtos rint floor ceil fabs stof sin cos sqrt pow min max bound randomvec tokenize argc argv strlen strcat substr strzone strunzone |
| `kits/quakec/text.cpp` | `porting/shooters-edge/builtins.md` (clean room) | ftos vtos number formatting (§ The standard numbers) |
| `tests/fall_line_army_door_test.cpp` | `game5/tests/army_test.ts` | the door guns by the rules of fire |
| `tests/fall_line_army_steal_test.cpp` | `game5/tests/army_test.ts` | a machine taken at its pilot's door and one rammed down |
| `tests/mountain_generate_test.cpp` |  | generateLevel levelDigest analyzeLevel |
| `tests/mountain_park_test.cpp` | `game5/engine/mapgen/trick-field.ts` | the terrain park (R20) |
| `tests/mountain_real_face_test.cpp` | `game5/tests/real_faces_test.ts` | every face decodes to a mountain over its floor; a face builds a clean map |
| `tests/mountain_real_hints_test.cpp` | `game5/tests/real_faces_test.ts` | every face's hints decode onto its map; the codec round trips |
| `tests/mountain_ski_cross_test.cpp` | `game5/engine/mapgen/ski-cross.ts` | the ski-cross course (R35) |
| `tests/mountain_ski_jump_test.cpp` | `game5/tests/ski_jump_test.ts` | the ski jumping hill (R43) |
| `tests/mountain_ski_routes_test.cpp` | `game5/engine/mapgen/ski-routes.ts` | the ski routes (R42) |
| `tests/mountain_slalom_test.cpp` | `game5/tests/slalom_test.ts` | the slalom course (R31) |
| `tests/mountain_speed_events_test.cpp` | `game5/tests/downhill_test.ts` | the speed events' courses (also super_g_test.ts, giant_slalom_test.ts) |
| `tests/mountain_speed_ski_test.cpp` | `game5/tests/speed_ski_test.ts` | the speed track (R34) |
