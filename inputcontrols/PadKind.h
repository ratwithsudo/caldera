#ifndef CALDERA_PADKIND_H
#define CALDERA_PADKIND_H

#include <QString>

struct _SDL_GameController;
typedef struct _SDL_GameController SDL_GameController;

/* Short name for the connected pad. Prompt glyphs key off this.
 * DualSense is the first set; other names are recognized so a later set can branch. */
QString padKind(SDL_GameController *pad);

#endif
