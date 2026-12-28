# The story of the town by night (the lines: see wood.story)
flags open done beat_ivy beat_basil beat_rue lampa1 lampa2 lampa3 lampb1 lampb2 lampb3 lampb4 lampc1 lampc2 lampc3 lampc4 lampc5 lampd1 streeta streetb streetc
group garden lampa1 lampa2 lampa3
group kitchen lampb1 lampb2 lampb3 lampb4
group stars lampc1 lampc2 lampc3 lampc4 lampc5
group streets streeta streetb streetc
boss saffron
wins lampd1
arrive town_arrive
sky any

say ivy | !beat_ivy !met:ivy | ivy_hello | show
say ivy | !beat_ivy | ivy_ask | show
say ivy | !streeta | ivy_lamps
say ivy | !done | ivy_basil
say ivy | | ivy_again | show

say basil | !beat_basil !met:basil has:housecricket | basil_known | show
say basil | !beat_basil !has:housecricket | basil_hello
say basil | !beat_basil | basil_cricket | show
say basil | !streetb | basil_lamps
say basil | !done | basil_rue
say basil | | basil_again | show

say rue | !beat_rue !pages>=6 | rue_few
say rue | !beat_rue !met:rue | rue_hello | show
say rue | !beat_rue | rue_ask | show
say rue | !streetc | rue_lamps
say rue | !done | rue_saffron
say rue | | rue_again | show

say saffron | done | saffron_again | show
say saffron | !met:saffron !all:streets | saffron_early
say saffron | !all:streets | saffron_streets
say saffron | | saffron_hello | show

say lampa1 | streeta | lamp_dark
say lampa1 | !beat_ivy | lamp_ivy
say lampa1 | | - | toggle:lampa1,lampa2 done:garden>streeta
say lampa2 | streeta | lamp_dark
say lampa2 | !beat_ivy | lamp_ivy
say lampa2 | | - | toggle:lampa1,lampa2,lampa3 done:garden>streeta
say lampa3 | streeta | lamp_dark
say lampa3 | !beat_ivy | lamp_ivy
say lampa3 | | - | toggle:lampa2,lampa3 done:garden>streeta
say lampb1 | streetb | lamp_dark
say lampb1 | !beat_basil | lamp_basil
say lampb1 | | - | toggle:lampb1,lampb2 done:kitchen>streetb
say lampb2 | streetb | lamp_dark
say lampb2 | !beat_basil | lamp_basil
say lampb2 | | - | toggle:lampb1,lampb2,lampb3 done:kitchen>streetb
say lampb3 | streetb | lamp_dark
say lampb3 | !beat_basil | lamp_basil
say lampb3 | | - | toggle:lampb2,lampb3,lampb4 done:kitchen>streetb
say lampb4 | streetb | lamp_dark
say lampb4 | !beat_basil | lamp_basil
say lampb4 | | - | toggle:lampb3,lampb4 done:kitchen>streetb
say lampc1 | streetc | lamp_dark
say lampc1 | !beat_rue | lamp_rue
say lampc1 | | - | toggle:lampc5,lampc1,lampc2 done:stars>streetc
say lampc2 | streetc | lamp_dark
say lampc2 | !beat_rue | lamp_rue
say lampc2 | | - | toggle:lampc1,lampc2,lampc3 done:stars>streetc
say lampc3 | streetc | lamp_dark
say lampc3 | !beat_rue | lamp_rue
say lampc3 | | - | toggle:lampc2,lampc3,lampc4 done:stars>streetc
say lampc4 | streetc | lamp_dark
say lampc4 | !beat_rue | lamp_rue
say lampc4 | | - | toggle:lampc3,lampc4,lampc5 done:stars>streetc
say lampc5 | streetc | lamp_dark
say lampc5 | !beat_rue | lamp_rue
say lampc5 | | - | toggle:lampc4,lampc5,lampc1 done:stars>streetc
say lampd1 | done | lamp_dark
say lampd1 | | lamp_last

say oven | has:housecricket | oven_known
say oven | day | oven
say oven | | oven_night

goal !beat_ivy | GOAL_IVY | npc:ivy
goal !streeta | GOAL_LAMPS_A | thing:lampa2
goal !met:basil | GOAL_BASIL | npc:basil
goal !beat_basil has:housecricket | GOAL_BASIL | npc:basil
goal !beat_basil | GOAL_SINGER | thing:oven
goal !streetb | GOAL_LAMPS_B | thing:lampb2
goal !beat_rue pages>=6 | GOAL_RUE | npc:rue
goal !beat_rue !pages>=6 | GOAL_PAGES2 | -
goal !streetc | GOAL_LAMPS_C | thing:lampc4
goal !done | GOAL_SAFFRON | npc:saffron
goal !pages>=12 | GOAL_FREE | -
goal | GOAL_HERE_FULL | -
