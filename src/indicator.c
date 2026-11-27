#include <glib/gi18n.h>
#include <ayatana/common/utils.h>
#include "indicator.h"

G_DEFINE_TYPE_WITH_PRIVATE (IndicatorKeyboard, indicator_keyboard, G_TYPE_OBJECT)

static GMenu* createLayoutSection (IndicatorKeyboard *self)
{
    GMenu *pSection = g_menu_new ();
    guint nLayouts = keyboard_GetNumLayouts (self->pPrivate->pKeyboard);

    for (guint nLayout = 0; nLayout < nLayouts; nLayout++)
    {
        gchar *sLanguage = NULL;
        gchar *sDescription = NULL;
        keyboard_GetLayout (self->pPrivate->pKeyboard, nLayout, &sLanguage, &sDescription);
        GMenuItem *pItem = g_menu_item_new (sDescription, NULL);
        g_free (sDescription);
        GVariant *pLayout = g_variant_new_byte (nLayout);
        g_menu_item_set_action_and_target_value (pItem, "indicator.layout", pLayout);
        gchar *sIcon = g_strconcat ("ayatana-appindicator-keyboard-", sLanguage, NULL);
        g_free (sLanguage);
        GIcon *pIcon = g_themed_icon_new_with_default_fallbacks (sIcon);
        g_free (sIcon);
        g_menu_item_set_icon (pItem, pIcon);
        g_object_unref (pIcon);
        g_menu_append_item (pSection, pItem);
        g_object_unref (pItem);
    }

    return pSection;
}

static void setCurrentLayoutIcon (IndicatorKeyboard *self)
{
    gchar *sLanguage = NULL;
    keyboard_GetLayout (self->pPrivate->pKeyboard, -1, &sLanguage, NULL);
    gchar *sIcon = g_strconcat ("ayatana-appindicator-keyboard-", sLanguage, NULL);
    g_free (sLanguage);
    app_indicator_set_icon (self->pPrivate->pIndicator, sIcon, _("Current keyboard layout"));
    g_free (sIcon);
}

static void onLayoutChanged (Keyboard *pKeyboard G_GNUC_UNUSED, gpointer pData)
{
    IndicatorKeyboard *self = INDICATOR_KEYBOARD(pData);
    setCurrentLayoutIcon (self);
}

static void onConfigChanged (Keyboard *pKeyboard G_GNUC_UNUSED, gpointer pData)
{
    IndicatorKeyboard *self = INDICATOR_KEYBOARD (pData);
    g_menu_remove (self->pPrivate->pMenu, 0);
    GMenu *pSection = createLayoutSection (self);
    g_menu_insert_section (self->pPrivate->pMenu, 0, NULL, G_MENU_MODEL (pSection));
    g_object_unref (pSection);
    setCurrentLayoutIcon (self);
}

static void onLayoutSelected (GSimpleAction *pAction G_GNUC_UNUSED, GVariant *pVariant, gpointer pData)
{
    IndicatorKeyboard *self = INDICATOR_KEYBOARD (pData);
    const guint8 nLayout = g_variant_get_byte (pVariant);
    keyboard_SetLayout (self->pPrivate->pKeyboard, nLayout);
}

static void onSettings (GSimpleAction *pAction G_GNUC_UNUSED, GVariant *pVariant G_GNUC_UNUSED, gpointer pData G_GNUC_UNUSED)
{
    gboolean bMate = ayatana_common_utils_is_mate ();

    if (bMate)
    {
        ayatana_common_utils_execute_command ("mate-keyboard-properties");
    }
}

static void onDisplay (GSimpleAction *pAction G_GNUC_UNUSED, GVariant *pVariant G_GNUC_UNUSED, gpointer pData)
{
    IndicatorKeyboard *self = INDICATOR_KEYBOARD (pData);
    guint nLayout = keyboard_GetLayoutIndex (self->pPrivate->pKeyboard);
    const gchar *sProgram = NULL;
    gboolean bMate = ayatana_common_utils_is_mate ();

    if (bMate)
    {
        sProgram = "matekbd-keyboard-display";
    }
    else
    {
        sProgram = "gkbd-keyboard-display";
    }

    gchar *sArgs = g_strdup_printf ("-g %i", nLayout + 1);
    ayatana_common_utils_execute_command_warn (sProgram, sArgs);
    g_free (sArgs);
}

static void onDispose (GObject *pObject)
{
    IndicatorKeyboard *self = INDICATOR_KEYBOARD (pObject);
    g_clear_object (&self->pPrivate->pKeyboard);
    g_clear_object (&self->pPrivate->pIndicator);
    g_clear_object (&self->pPrivate->pActionGroup);
    g_clear_object (&self->pPrivate->pMenu);

    G_OBJECT_CLASS(indicator_keyboard_parent_class)->dispose (pObject);
}

static void indicator_keyboard_init (IndicatorKeyboard *self)
{
    self->pPrivate = indicator_keyboard_get_instance_private (self);
    self->pPrivate->pKeyboard = keyboard_new ();
    self->pPrivate->pActionGroup = g_simple_action_group_new ();

    GSimpleAction *pAction = g_simple_action_new ("layout", G_VARIANT_TYPE_BYTE);
    g_signal_connect (pAction, "activate", G_CALLBACK (onLayoutSelected), self);
    g_action_map_add_action (G_ACTION_MAP (self->pPrivate->pActionGroup), G_ACTION (pAction));
    g_object_unref (pAction);

    pAction = g_simple_action_new ("settings", NULL);
    g_signal_connect (pAction, "activate", G_CALLBACK (onSettings), self);
    g_action_map_add_action (G_ACTION_MAP (self->pPrivate->pActionGroup), G_ACTION (pAction));
    g_object_unref (pAction);

    pAction = g_simple_action_new ("display", NULL);
    g_signal_connect (pAction, "activate", G_CALLBACK (onDisplay), self);
    g_action_map_add_action (G_ACTION_MAP (self->pPrivate->pActionGroup), G_ACTION (pAction));
    g_object_unref (pAction);

    self->pPrivate->pMenu = g_menu_new ();

    GMenu *pSection = createLayoutSection (self);
    g_menu_append_section (self->pPrivate->pMenu, NULL, G_MENU_MODEL (pSection));
    g_object_unref (pSection);

    pSection = g_menu_new ();
    g_menu_append (pSection, _("Show Current Layout"), "indicator.display");
    g_menu_append_section (self->pPrivate->pMenu, NULL, G_MENU_MODEL (pSection));
    g_object_unref (pSection);

    pSection = g_menu_new ();
    g_menu_append (pSection, _("Keyboard Settings..."), "indicator.settings");
    g_menu_append_section (self->pPrivate->pMenu, NULL, G_MENU_MODEL (pSection));
    g_object_unref (pSection);

    self->pPrivate->pIndicator = app_indicator_new ("ayatana-appindicator-keyboard", "ayatana-appindicator-keyboard-En", APP_INDICATOR_CATEGORY_HARDWARE);
    app_indicator_set_menu (self->pPrivate->pIndicator, self->pPrivate->pMenu);
    app_indicator_set_actions (self->pPrivate->pIndicator, self->pPrivate->pActionGroup);
    app_indicator_set_tooltip (self->pPrivate->pIndicator, NULL, NULL, _("Keyboard layout switcher and settings"));
    app_indicator_set_status (self->pPrivate->pIndicator, APP_INDICATOR_STATUS_ACTIVE);
    app_indicator_set_title (self->pPrivate->pIndicator, _("Keyboard"));
    app_indicator_set_ordering_index (self->pPrivate->pIndicator, -1);
    setCurrentLayoutIcon (self);

    g_signal_connect (self->pPrivate->pKeyboard, "layout-changed", G_CALLBACK (onLayoutChanged), self);
    g_signal_connect (self->pPrivate->pKeyboard, "config-changed", G_CALLBACK (onConfigChanged), self);
}

static void indicator_keyboard_class_init (IndicatorKeyboardClass *pClass)
{
    GObjectClass *pObjectClass = G_OBJECT_CLASS (pClass);
    pObjectClass->dispose = onDispose;
}

IndicatorKeyboard* indicator_keyboard_new (void)
{
    GObject *pObject = g_object_new (INDICATOR_KEYBOARD_TYPE, NULL);

    return INDICATOR_KEYBOARD (pObject);
}

void indicator_keyboard_add_keyboard_source (IndicatorKeyboard *self)
{
    keyboard_AddSource (self->pPrivate->pKeyboard);
}
