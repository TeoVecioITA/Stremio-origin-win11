/* The person's own lists ("To watch together", "Christmas"): made and filled from a card's menu, each a row on Home.
   Kept on this TV for this profile ("myLists"); the Stremio account knows nothing of them. The latest added first */
#ifndef SB_LISTS_H
#define SB_LISTS_H
#include "core/stremio.h"
#define LISTS_MAX 8
#define LIST_ITEMS 100
int         lists_n(void);
const char *lists_id(int i);                    /* "" none; stable: Home's layout knows the row by it */
const char *lists_name(int i);
int         lists_count(int i);
int         lists_has(int i, const char *id);
int         lists_new(const char *name);        /* its place; one of that name already: that one; -1 full or no name */
void        lists_toggle(int i, const Item *it);/* in, or out */
void        lists_delete(int i);
int         lists_items(int i, ItemList *out);  /* its titles (itemlist_clear is the caller's) */
#endif
