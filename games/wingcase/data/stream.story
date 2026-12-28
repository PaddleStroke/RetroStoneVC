# The story of the mill stream (the lines: see wood.story)
flags open done sluice ramp beat_cress beat_sedge turned
boss rye
wins ramp
arrive stream_arrive
sky wind

say cress | !beat_cress !met:cress | cress_hello | show
say cress | !beat_cress | cress_ask | show
say cress | !has:mayfly,caddis,stonefly,goldenring | cress_friends
say cress | !done !beat_sedge | cress_sedge
say cress | !done | cress_rye
say cress | | cress_again | show

say sedge | !beat_cress | sedge_cress
say sedge | !beat_sedge !pages>=4 | sedge_few
say sedge | !beat_sedge !met:sedge | sedge_hello | show
say sedge | !beat_sedge | sedge_ask | show
say sedge | !has:mayfly,caddis,stonefly,goldenring | sedge_tip
say sedge | | sedge_again | show

say rye | done night | rye_night
say rye | done | rye_again | show
say rye | !met:rye !has:mayfly,caddis,stonefly,goldenring | rye_early
say rye | !beat_cress | rye_cress
say rye | !has:mayfly,caddis,stonefly,goldenring | rye_proof
say rye | !beat_sedge | rye_sedge
say rye | | rye_hello | show

say wheel | !turned | wheel_first | toggle:sluice set:turned
say wheel | | - | toggle:sluice

goal !beat_cress | GOAL_CRESS | npc:cress
goal !beat_sedge pages>=4 | GOAL_SEDGE | npc:sedge
goal !has:mayfly,caddis,stonefly,goldenring | GOAL_FRIENDS | -
goal !beat_sedge !pages>=4 | GOAL_PAGES2 | -
goal !done | GOAL_RYE | npc:rye
goal !been:heath | GOAL_HEATH | gate:heath
goal !pages>=11 | GOAL_FREE | -
goal | GOAL_HERE_FULL | -
