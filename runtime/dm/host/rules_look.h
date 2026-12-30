// What a rules file asks the log about the running game (hle_rules_look.c), beside the values of its tables (rules.h ru_show). All of it is called from the rules thread (hle_rules.c)
#pragma once
#include "rules.h"

void rl_open(const module_t *main_mod);                             // before anything else here
void rl_code(const ru_set *s);                                      // "show code", "show calls": answered at once
void rl_tables(const ru_set *sets, int nsets, const ru_inst *x, int nx);   // "show readers", "show effects": where the tables are, at first and each time they have moved
int  rl_busy(void);                                                 // whether either is on: rl_step then wants to be called fifty times a second
void rl_pages_open(void);                                           // before the host looks at the tables itself: the watched pages can be read until the next rl_step
void rl_step(double t, uint64_t player);                            // t: seconds since the start; player: the address of the player's object, 0: there is none now
void rl_moment(const ru_set *sets, int nsets, double t, uint64_t player, const char *why);   // a moment worth a look (FP was spent): the effects there and then, "show memory"
