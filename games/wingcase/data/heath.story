# The story of the red heath (the lines: see wood.story)
flags open done flags door1 door2 door3 door4 door5 door6 beat_broom beat_heather
group doors door1 door2 door3 door4 door5 door6
boss thrift
arrive heath_arrive
sky sun
watch door1 fieldcricket
watch door2 tigerbeetle
watch door3 sandwasp
watch door4 velvetant
watch door6 potterwasp

say broom | !beat_broom !met:broom | broom_hello | show
say broom | !beat_broom | broom_ask | show
say broom | !flags | broom_heather
say broom | !done | broom_doors
say broom | | broom_again | show

say heather | !flags | heather_hello | set:flags
say heather | !beat_heather !count:doors>=3 !all:doors | heather_doors
say heather | !beat_heather !pages>=5 | heather_few
say heather | !beat_heather | heather_show | show
say heather | !all:doors | heather_more
say heather | | heather_again | show

say thrift | done night | thrift_night
say thrift | done | thrift_again | show
say thrift | !met:thrift !all:doors | thrift_early
say thrift | !flags | thrift_noflag
say thrift | !all:doors | thrift_doors
say thrift | !beat_broom | thrift_broom
say thrift | !beat_heather | thrift_heather
say thrift | | thrift_hello | show

say door1 | door1 | door_done
say door1 | !flags | door_who
say door1 | | door1_see | set:door1
say door2 | door2 | door_done
say door2 | !flags | door_who
say door2 | | door2_see | set:door2
say door3 | door3 | door_done
say door3 | !flags | door_who
say door3 | | door3_see | set:door3
say door4 | door4 | door_done
say door4 | !flags | door_who
say door4 | | door4_see | set:door4
say door5 | door5 | door_done
say door5 | !flags | door_who
say door5 | | door5_see | set:door5
say door6 | door6 | door_done
say door6 | !flags | door_who
say door6 | | door6_see | set:door6

goal !beat_broom | GOAL_BROOM | npc:broom
goal !flags | GOAL_HEATHER | npc:heather
goal !beat_heather count:doors>=3 pages>=5 | GOAL_HEATHER | npc:heather
goal !all:doors night | GOAL_DOORS_NIGHT | door:doors
goal !all:doors | GOAL_DOORS | door:doors
goal !beat_heather !pages>=5 | GOAL_PAGES2 | -
goal !done | GOAL_THRIFT | npc:thrift
goal !been:town | GOAL_TOWN | gate:town
goal !pages>=11 | GOAL_FREE | -
goal | GOAL_HERE_FULL | -
