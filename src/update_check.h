/* Tells the player after the jailbreak when a newer Leonida is out (update_check.c). It only looks. */
#ifndef LEONIDA_UPDATE_CHECK_H
#define LEONIDA_UPDATE_CHECK_H

#pragma GCC visibility push(hidden)
/* From the loop that waits for GTA VI, again and again: never waits for the network. The only one of the two that writes to the log. */
void update_home(int wait);                  /* wait: do not ask now, and not right after */
int update_asking(void);                     /* the question is under way */
/* GTA VI has started: a question that is under way ends at once, and is asked again back on the home screen. */
void update_away(void);
#pragma GCC visibility pop
#endif
