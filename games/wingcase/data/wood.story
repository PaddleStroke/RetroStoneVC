# The story of the old wood. build_assets.py turns it into tables; story.c plays them.
#   flags a b ...          what can be true (at most 32, new ones only at the end: a save holds them as bits); `open` opens the way on, `done`: the boss is won
#   group NAME a b ...     several flags together
#   say WHO | conditions | talk | what follows     the first line whose conditions all hold is said; WHO: a person, or a thing of the map
#        conditions: flag  !flag  met:who  all:group  !all:group  count:group>=n  pages>=n (of this habitat)  has:sp,sp  !has:sp,sp  night  day
#        what follows: show (asks; a won show sets beat_WHO, for the boss `done`)   set:flag   toggle:flag,flag   quiz:right,wrong,wrong (right sets the thing's flag)
#        done:group>flag (when the whole group is set, the flag too).  talk "-": nothing is said
#        {n} in a talk: what is missing of the last !all, !has or pages condition of the line, else the pages
#   goal conditions | WORD | npc:who / thing:name / gate:area / quiz:group / door:group / -      the first that holds is what the player is told
#   watch thing species    somebody sits at this thing and slips away when one comes too fast
#   wins a b               flags the boss's show sets besides `done` and `open`
#   (the talks WHO_won and WHO_lost follow a show; NAME_yes a right answer)
flags open done beat_bryony beat_burdock tree1 tree2 tree3 tree4
group trees tree1 tree2 tree3 tree4
boss linden
arrive wood_arrive
sky rain

say bryony | !beat_bryony !met:bryony | bryony_hello | show
say bryony | !beat_bryony | bryony_ask | show
say bryony | !all:trees | bryony_trees
say bryony | !done !beat_burdock | bryony_burdock
say bryony | !done | bryony_linden
say bryony | | bryony_again | show

say burdock | !beat_burdock !pages>=3 | burdock_few
say burdock | !beat_burdock !met:burdock | burdock_hello | show
say burdock | !beat_burdock | burdock_ask | show
say burdock | !all:trees | burdock_tip
say burdock | | burdock_again | show

say linden | done night | linden_night
say linden | done | linden_again | show
say linden | !met:linden !all:trees | linden_early
say linden | !all:trees | linden_trees
say linden | !beat_burdock | linden_burdock
say linden | | linden_hello | show

say tree1 | tree1 | tree_ring
say tree1 | !beat_bryony | tree_cross
say tree1 | | tree1_ask | quiz:hornet,woodant,dorbeetle
say tree2 | tree2 | tree_ring
say tree2 | !beat_bryony | tree_cross
say tree2 | | tree2_ask | quiz:horntail,nutweevil,sexton
say tree3 | tree3 | tree_ring
say tree3 | !beat_bryony | tree_cross
say tree3 | | tree3_ask | quiz:waspbeetle,speckled,dorbeetle
say tree4 | tree4 | tree_ring
say tree4 | !beat_bryony | tree_cross
say tree4 | | tree4_ask | quiz:snakefly,peppered,oakcricket

goal !met:bryony | GOAL_BRYONY | npc:bryony
goal !beat_bryony | GOAL_BRYONY | npc:bryony
goal !all:trees | GOAL_TREES | quiz:trees
goal !beat_burdock pages>=3 day | GOAL_BURDOCK_DAY | npc:burdock
goal !beat_burdock pages>=3 | GOAL_BURDOCK | npc:burdock
goal !all:trees | GOAL_TREEPAGES | -
goal !beat_burdock !pages>=3 | GOAL_PAGES2 | -
goal !done | GOAL_LINDEN | npc:linden
goal !been:stream | GOAL_STREAM | gate:stream
goal !pages>=12 | GOAL_FREE | -
goal | GOAL_HERE_FULL | -
