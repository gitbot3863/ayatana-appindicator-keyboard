#ifndef __INDICATOR_KEYBOARD_H__
#define __INDICATOR_KEYBOARD_H__

#include <ayatana-appindicator.h>
#include "keyboard.h"

G_BEGIN_DECLS

#define INDICATOR_KEYBOARD(pObject) (G_TYPE_CHECK_INSTANCE_CAST((pObject), INDICATOR_KEYBOARD_TYPE, IndicatorKeyboard))
#define INDICATOR_KEYBOARD_TYPE (indicator_keyboard_get_type ())

typedef struct
{
    AppIndicator *pIndicator;
    GMenu *pMenu;
    GSimpleActionGroup *pActionGroup;
    Keyboard *pKeyboard;
} IndicatorKeyboardPrivate;

typedef struct
{
    GObject pParent;
    IndicatorKeyboardPrivate *pPrivate;
} IndicatorKeyboard;

typedef struct
{
    GObjectClass pParentClass;
} IndicatorKeyboardClass;

GType indicator_keyboard_get_type (void);
IndicatorKeyboard* indicator_keyboard_new (void);
void indicator_keyboard_add_keyboard_source (IndicatorKeyboard *pService);

G_END_DECLS

#endif
