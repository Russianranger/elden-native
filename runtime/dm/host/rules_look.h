// What a rules file asks the log about the running game (hle_rules_look.c), beside the values of its tables (rules.h ru_show). All of it is called from the rules thread (hle_rules.c)
#pragma once
#include "rules.h"
#include "summons.h"

void rl_open(const module_t *main_mod);                             // before anything else here
void rl_code(const ru_set *s);                                      // "show code", "show calls": answered at once
void rl_tables(const ru_set *sets, int nsets, const ru_inst *x, int nx);   // "show readers", "show effects": where the tables are, at first and each time they have moved
int  rl_busy(void);                                                 // whether either is on: rl_step then wants to be called fifty times a second
void rl_pages_open(void);                                           // before the host looks at the tables itself: the watched pages can be read until the next rl_step
void rl_step(double t, uint64_t player);                            // t: seconds since the start; player: the address of the player's object, 0: there is none now
void rl_code_at(uint64_t place, const char *why);                   // the function of main around this place, for the log, once
void rl_moment(const ru_set *sets, int nsets, double t, uint64_t player, const char *why);   // a moment worth a look (FP was spent): the effects there and then, "show memory"

// What a rules file has the host do with those the game has called for the player (hle_rules_summons.c)
void rs_open(const ru_set *sets, int nsets, const sm_form *form);   // form: where things are in this build's objects, NULL: not known, and nothing is done
int  rs_on(void);                                                   // whether a file has any: rs_step then wants to be called fifty times a second
void rs_need(uint8_t *need);                                        // the tables it looks into, by their place in ru_tables
void rs_before(const ru_mem *w, ru_inst *x, int nx);                // the tables as the game has them, before the first rule
void rs_tables(const ru_mem *w, ru_inst *x, int nx);                // the rules are in them: at first, and each time they have moved
void rs_step(double t, uint64_t world, uint64_t player, const int32_t hp[2]);   // t: seconds since the start; world: the object with every character; player: its own, 0: there is none now; hp: now and at most

int  rs_out(void);                                                  // how many of them are out
int  rs_slow(void);                                                 // and how many of these the game works on less often, for a line of the file ("every")

// Where the main thread's time goes (hle_rules_work.c)
void rw_open(const ru_set *sets, int nsets);
int  rw_waits(void);                                                // whether it is still to look at a crowd as the game has it: until then nothing is done to make one cheaper
void rw_step(double t, double there, int out);                      // t: seconds since the start; there: for how many the player has been in the world, less than 0: is not; out: rs_out

// Texts of a rules file (hle_rules_texts.c)
void rules_walk(void (*run)(void *ctx, uint64_t lo, uint64_t hi), void *ctx);   // hle_rules.c: every run of pages the game has written in its private memory
int  rt_step(double t, const ru_set *sets, int nsets, const ru_mem *w, const ru_inst *x, int nx, uint8_t *buf, size_t n);   // while the player is in the world; buf: room to read into
