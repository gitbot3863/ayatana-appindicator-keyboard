#ifndef __KEYBOARD_H__
#define __KEYBOARD_H__

#include <glib.h>
#include <libxklavier/xklavier.h>

G_BEGIN_DECLS

#define KEYBOARD(pObject) (G_TYPE_CHECK_INSTANCE_CAST ((pObject), KEYBOARD_TYPE, Keyboard))
#define KEYBOARD_TYPE (keyboard_get_type ())

typedef struct
{
    GSource *pSource;
    XklEngine *pEngine;
    GHashTable *lLayouts;
    Display *pDisplay;
    XklConfigRec *pConfigRec;
    guint nLayout;
    gulong nStateChangedHandler;
    gulong nConfigChangedHandler;
    gboolean bReady;
    gboolean bListening;
} KeyboardPrivate;

typedef struct
{
    GObject pParent;
    KeyboardPrivate *pPrivate;
} Keyboard;

typedef struct
{
    GObjectClass pParentClass;
} KeyboardClass;

GType keyboard_get_type (void);
Keyboard* keyboard_new (void);
void keyboard_AddSource (Keyboard *pKeyboard);
guint keyboard_GetNumLayouts (Keyboard *pKeyboard);
guint keyboard_GetLayoutIndex (Keyboard *pKeyboard);
void keyboard_GetLayout (Keyboard *pKeyboard, gint nLayout, gchar **pLanguage, gchar **pDescription);
void keyboard_SetLayout (Keyboard *pKeyboard, gint nLayout);

G_END_DECLS

#endif
