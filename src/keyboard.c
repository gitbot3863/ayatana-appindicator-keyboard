#include <X11/Xlib.h>
#include <xkbcommon/xkbregistry.h>
#include "languages.h"
#include "keyboard.h"

G_DEFINE_TYPE_WITH_PRIVATE (Keyboard, keyboard, G_TYPE_OBJECT)

enum
{
    LAYOUT_CHANGED,
    CONFIG_CHANGED,
    LAST_SIGNAL
};

static guint m_lSignals[LAST_SIGNAL];

typedef struct
{
    gchar *sId;
    gchar *sLanguage;
    gchar *sDescription;
} Layout;

typedef struct
{
    GSource cSource;
    Keyboard *pKeyboard;
    GPollFD cPollFD;
} Source;

static gboolean onEnginePrepare (GSource *pSource, gint *pTimeout)
{
    Source *pXSource = (Source*) pSource;
    gint nEventsPending = XEventsQueued (pXSource->pKeyboard->pPrivate->pDisplay, QueuedAlready);
    *pTimeout = -1;

    return nEventsPending > 0;
}

static gboolean onEngineCheck (GSource *pSource)
{
    Source *pXSource = (Source*) pSource;
    gboolean bDisconnected = (pXSource->cPollFD.revents & (G_IO_HUP | G_IO_ERR | G_IO_NVAL)) != 0;

    if (bDisconnected)
    {
        return TRUE;
    }

    gboolean bPollReady = (pXSource->cPollFD.revents & G_IO_IN) != 0;
    gboolean bEventsPending = XEventsQueued (pXSource->pKeyboard->pPrivate->pDisplay, QueuedAlready) > 0;

    return bPollReady || bEventsPending;
}

static gboolean onEngineDispatch (GSource *pSource, GSourceFunc pCallback G_GNUC_UNUSED, gpointer pData G_GNUC_UNUSED)
{
    Source *pXSource = (Source*) pSource;

    if ((pXSource->cPollFD.revents & (G_IO_HUP | G_IO_ERR | G_IO_NVAL)) != 0)
    {
        g_warning ("X11 connection closed");

        return G_SOURCE_REMOVE;
    }

    gint nEvents = XEventsQueued (pXSource->pKeyboard->pPrivate->pDisplay, QueuedAfterReading);

    while (nEvents > 0)
    {
        XEvent cEvent;
        XNextEvent (pXSource->pKeyboard->pPrivate->pDisplay, &cEvent);
        xkl_engine_filter_events (pXSource->pKeyboard->pPrivate->pEngine, &cEvent);
        nEvents = XEventsQueued (pXSource->pKeyboard->pPrivate->pDisplay, QueuedAfterReading);
    }

    return G_SOURCE_CONTINUE;
}

static GSourceFuncs m_cSourceFuncs =
{
    .prepare = onEnginePrepare,
    .check = onEngineCheck,
    .dispatch = onEngineDispatch,
    .finalize = NULL,
    .closure_callback = NULL,
    .closure_marshal = NULL
};

static void freeLayout (gpointer pData)
{
    Layout *pLayout = pData;

    g_return_if_fail (pLayout != NULL);

    g_free (pLayout->sId);
    g_free (pLayout->sLanguage);
    g_free (pLayout->sDescription);
    g_free (pLayout);
}

static void onEngineStateChanged (XklEngine *pEngine G_GNUC_UNUSED, XklEngineStateChange eChange, gint nGroup, gboolean bRestore G_GNUC_UNUSED, gpointer pData)
{
    Keyboard *self = KEYBOARD (pData);

    if (eChange == GROUP_CHANGED)
    {
        guint nLayouts = keyboard_GetNumLayouts (self);

        if (nGroup >= 0 && (guint) nGroup < nLayouts && (guint) nGroup != self->pPrivate->nLayout)
        {
            self->pPrivate->nLayout = nGroup;
            g_signal_emit (self, m_lSignals[LAYOUT_CHANGED], 0);
        }
    }
}

static void onEngineConfigChanged (XklEngine *pEngine G_GNUC_UNUSED, gpointer pData)
{
    Keyboard *self = KEYBOARD (pData);
    XklConfigRec *pConfigRec = xkl_config_rec_new ();

    if (pConfigRec == NULL)
    {
        g_warning ("Failed to create keyboard configuration record");

        return;
    }

    gboolean bConfigLoaded = xkl_config_rec_get_from_server (pConfigRec, self->pPrivate->pEngine);

    if (!bConfigLoaded)
    {
        g_warning ("Failed to retrieve keyboard configuration");
        g_object_unref (pConfigRec);

        return;
    }

    gboolean bConfigChanged = FALSE;
    gboolean bLayoutChanged = FALSE;
    gboolean bEquals = xkl_config_rec_equals (self->pPrivate->pConfigRec, pConfigRec);

    if (!bEquals)
    {
        guint nStoredLayouts = keyboard_GetNumLayouts (self);
        guint nLayouts = 0;

        if (pConfigRec->layouts != NULL)
        {
            nLayouts = g_strv_length (pConfigRec->layouts);
        }

        gboolean bBadSignal = FALSE;
        gboolean bResetLayout = FALSE;

        if (nStoredLayouts > nLayouts)
        {
            // Pairing a Bluetooth device does this sometimes
            if (pConfigRec->variants == NULL || pConfigRec->variants[0] == NULL)
            {
                bBadSignal = TRUE;
            }
            else
            {
                bResetLayout = TRUE;
            }
        }

        if (bBadSignal)
        {
            g_debug ("Ignoring transient keyboard configuration change");
        }
        else
        {
            guint nOldLayout = self->pPrivate->nLayout;

            if (bResetLayout)
            {
                xkl_engine_lock_group (self->pPrivate->pEngine, 0);
                self->pPrivate->nLayout = 0;
            }

            g_set_object (&self->pPrivate->pConfigRec, pConfigRec);
            nLayouts = keyboard_GetNumLayouts (self);

            if (!bResetLayout)
            {
                XklState *pState = xkl_engine_get_current_state (self->pPrivate->pEngine);

                if (pState != NULL && pState->group >= 0 && (guint) pState->group < nLayouts)
                {
                    self->pPrivate->nLayout = pState->group;
                }
                else if (nLayouts > 0)
                {
                    self->pPrivate->nLayout = 0;
                    xkl_engine_lock_group (self->pPrivate->pEngine, 0);
                }
                else
                {
                    self->pPrivate->nLayout = 0;
                }
            }

            bLayoutChanged = nOldLayout != self->pPrivate->nLayout;
            bConfigChanged = TRUE;
        }
    }

    g_object_unref (pConfigRec);

    if (bLayoutChanged)
    {
        g_signal_emit (self, m_lSignals[LAYOUT_CHANGED], 0);
    }

    if (bConfigChanged)
    {
        g_signal_emit (self, m_lSignals[CONFIG_CHANGED], 0);
    }
}

void keyboard_AddSource (Keyboard *pKeyboard)
{
    if (!pKeyboard->pPrivate->bReady || pKeyboard->pPrivate->pSource != NULL)
    {
        return;
    }

    pKeyboard->pPrivate->nStateChangedHandler = g_signal_connect (pKeyboard->pPrivate->pEngine, "X-state-changed", G_CALLBACK (onEngineStateChanged), pKeyboard);
    pKeyboard->pPrivate->nConfigChangedHandler = g_signal_connect (pKeyboard->pPrivate->pEngine, "X-config-changed", G_CALLBACK (onEngineConfigChanged), pKeyboard);
    xkl_engine_start_listen (pKeyboard->pPrivate->pEngine, XKLL_TRACK_KEYBOARD_STATE);
    pKeyboard->pPrivate->bListening = TRUE;
    GSource *pSource = g_source_new (&m_cSourceFuncs, sizeof (Source));
    Source *pXSource = (Source*) pSource;
    pXSource->pKeyboard = pKeyboard;
    pXSource->cPollFD.fd = ConnectionNumber (pKeyboard->pPrivate->pDisplay);
    pXSource->cPollFD.events = G_IO_IN | G_IO_HUP | G_IO_ERR;
    pXSource->cPollFD.revents = 0;
    g_source_add_poll (pSource, &pXSource->cPollFD);
    g_source_set_name (pSource, "keyboard-x11-events");
    guint nSourceId = g_source_attach (pSource, NULL);

    if (nSourceId == 0)
    {
        g_source_unref (pSource);
        xkl_engine_stop_listen (pKeyboard->pPrivate->pEngine, XKLL_TRACK_KEYBOARD_STATE);
        pKeyboard->pPrivate->bListening = FALSE;
        g_signal_handler_disconnect (pKeyboard->pPrivate->pEngine, pKeyboard->pPrivate->nStateChangedHandler);
        g_signal_handler_disconnect (pKeyboard->pPrivate->pEngine, pKeyboard->pPrivate->nConfigChangedHandler);
        pKeyboard->pPrivate->nStateChangedHandler = 0;
        pKeyboard->pPrivate->nConfigChangedHandler = 0;
        g_warning ("Failed to attach X11 event source");

        return;
    }

    pKeyboard->pPrivate->pSource = pSource;
}

guint keyboard_GetNumLayouts (Keyboard *pKeyboard)
{
    guint nLayouts = 0;

    if (pKeyboard->pPrivate->pConfigRec != NULL && pKeyboard->pPrivate->pConfigRec->layouts != NULL)
    {
        nLayouts = g_strv_length (pKeyboard->pPrivate->pConfigRec->layouts);
    }

    return nLayouts;
}

guint keyboard_GetLayoutIndex (Keyboard *pKeyboard)
{
    return pKeyboard->pPrivate->nLayout;
}

void keyboard_GetLayout (Keyboard *pKeyboard, gint nLayout, gchar **pLanguage, gchar **pDescription)
{
    if (pLanguage != NULL)
    {
        *pLanguage = NULL;
    }

    if (pDescription != NULL)
    {
        *pDescription = NULL;
    }

    if (nLayout == -1)
    {
        nLayout = pKeyboard->pPrivate->nLayout;
    }

    guint nLayouts = keyboard_GetNumLayouts (pKeyboard);

    if (!(nLayout >= 0 && (guint) nLayout < nLayouts))
    {
        if (pLanguage != NULL)
        {
            *pLanguage = g_strdup ("00");
        }

        if (pDescription != NULL)
        {
            *pDescription = g_strdup ("Unknown layout");
        }

        return;
    }

    const gchar *sLayout = pKeyboard->pPrivate->pConfigRec->layouts[nLayout];
    const gchar *sVariant = NULL;

    if (pKeyboard->pPrivate->pConfigRec->variants != NULL)
    {
        sVariant = pKeyboard->pPrivate->pConfigRec->variants[nLayout];
    }

    if (sLayout == NULL)
    {
        if (pLanguage != NULL)
        {
            *pLanguage = g_strdup ("00");
        }

        if (pDescription != NULL)
        {
            *pDescription = g_strdup ("Unknown layout");
        }

        return;
    }

    gchar *sId = NULL;

    if (sVariant != NULL && sVariant[0] != '\0')
    {
        sId = g_strjoin ("+", sLayout, sVariant, NULL);
    }
    else
    {
        sId = g_strdup (sLayout);
    }

    gpointer pData = g_hash_table_lookup (pKeyboard->pPrivate->lLayouts, sId);
    const Layout *pLayout = pData;

    if (pLayout != NULL)
    {
        if (pLanguage != NULL)
        {
            *pLanguage = g_strdup (pLayout->sLanguage);
        }

        if (pDescription != NULL)
        {
            *pDescription = g_strdup (pLayout->sDescription);
        }
    }
    else
    {
        const gchar *sLanguage = lookupLanguage (sId);

        if (pLanguage != NULL)
        {
            *pLanguage = g_strdup (sLanguage);
        }

        if (pDescription != NULL)
        {
            *pDescription = g_strdup (sId);
        }
    }

    g_free (sId);
}

void keyboard_SetLayout (Keyboard *pKeyboard, gint nLayout)
{
    guint nLayouts = keyboard_GetNumLayouts (pKeyboard);

    if (pKeyboard->pPrivate->bReady && nLayout >= 0 && (guint) nLayout < nLayouts)
    {
        xkl_engine_lock_group (pKeyboard->pPrivate->pEngine, nLayout);
        pKeyboard->pPrivate->nLayout = nLayout;
        g_signal_emit (pKeyboard, m_lSignals[LAYOUT_CHANGED], 0);
    }
}

static void onDispose (GObject *pObject)
{
    Keyboard *self = KEYBOARD (pObject);

    if (self->pPrivate->pSource != NULL)
    {
        g_source_destroy (self->pPrivate->pSource);
        g_source_unref (self->pPrivate->pSource);
        self->pPrivate->pSource = NULL;
    }

    if (self->pPrivate->pEngine != NULL)
    {
        if (self->pPrivate->nStateChangedHandler != 0)
        {
            g_signal_handler_disconnect (self->pPrivate->pEngine, self->pPrivate->nStateChangedHandler);
            self->pPrivate->nStateChangedHandler = 0;
        }

        if (self->pPrivate->nConfigChangedHandler != 0)
        {
            g_signal_handler_disconnect (self->pPrivate->pEngine, self->pPrivate->nConfigChangedHandler);
            self->pPrivate->nConfigChangedHandler = 0;
        }

        if (self->pPrivate->bListening)
        {
            xkl_engine_stop_listen (self->pPrivate->pEngine, XKLL_TRACK_KEYBOARD_STATE);
            self->pPrivate->bListening = FALSE;
        }

        g_clear_object (&self->pPrivate->pEngine);
    }

    if (self->pPrivate->pDisplay != NULL)
    {
        XCloseDisplay (self->pPrivate->pDisplay);
        self->pPrivate->pDisplay = NULL;
    }

    self->pPrivate->bReady = FALSE;
    g_clear_object (&self->pPrivate->pConfigRec);
    g_clear_pointer (&self->pPrivate->lLayouts, g_hash_table_destroy);
    G_OBJECT_CLASS (keyboard_parent_class)->dispose (pObject);
}

static void keyboard_class_init (KeyboardClass *pClass)
{
    GObjectClass *pObjectClass = G_OBJECT_CLASS (pClass);
    pObjectClass->dispose = onDispose;
    m_lSignals[LAYOUT_CHANGED] = g_signal_new ("layout-changed", G_TYPE_FROM_CLASS (pClass), G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL, G_TYPE_NONE, 0);
    m_lSignals[CONFIG_CHANGED] = g_signal_new ("config-changed", G_TYPE_FROM_CLASS (pClass), G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL, G_TYPE_NONE, 0);
}

Keyboard* keyboard_new (void)
{
    GObject *pObject = g_object_new (KEYBOARD_TYPE, NULL);

    return KEYBOARD (pObject);
}

static void keyboard_init (Keyboard *self)
{
    self->pPrivate = keyboard_get_instance_private (self);
    self->pPrivate->lLayouts = g_hash_table_new_full (g_str_hash, g_str_equal, NULL, freeLayout);
    struct rxkb_context *pContext = rxkb_context_new (RXKB_CONTEXT_LOAD_EXOTIC_RULES);

    if (pContext == NULL)
    {
        g_warning ("Failed to create XKB registry context");

        return;
    }

    gboolean bPathsLoaded = rxkb_context_include_path_append_default (pContext);

    if (!bPathsLoaded)
    {
        g_warning ("Failed to include default XKB registry paths");
        rxkb_context_unref (pContext);

        return;
    }

    gboolean bParsed = rxkb_context_parse (pContext, "evdev");

    if (!bParsed)
    {
        g_warning ("Failed to parse XKB descriptions");
        rxkb_context_unref (pContext);

        return;
    }

    struct rxkb_layout *pRxkbLayout = rxkb_layout_first (pContext);

    while (pRxkbLayout != NULL)
    {
        const gchar *sLayout = rxkb_layout_get_name (pRxkbLayout);
        const gchar *sVariant = rxkb_layout_get_variant (pRxkbLayout);
        const gchar *sDescription = rxkb_layout_get_description (pRxkbLayout);

        if (sLayout != NULL)
        {
            if (sDescription == NULL)
            {
                sDescription = sLayout;
            }

            const gchar *sTranslated = g_dgettext ("xkeyboard-config", sDescription);
            Layout *pLayout = g_new0 (Layout, 1);

            if (sVariant != NULL && sVariant[0] != '\0')
            {
                pLayout->sId = g_strjoin ("+", sLayout, sVariant, NULL);
            }
            else
            {
                pLayout->sId = g_strdup (sLayout);
            }

            pLayout->sLanguage = g_strdup (lookupLanguage (pLayout->sId));
            pLayout->sDescription = g_strdup (sTranslated);
            gboolean bContains = g_hash_table_contains (self->pPrivate->lLayouts, pLayout->sId);

            if (!bContains)
            {
                g_debug ("    {\"%s\", \"%s\"}, //%s", pLayout->sLanguage, pLayout->sId, pLayout->sDescription);
            }

            g_hash_table_replace (self->pPrivate->lLayouts, pLayout->sId, pLayout);
        }

        pRxkbLayout = rxkb_layout_next (pRxkbLayout);
    }

    rxkb_context_unref (pContext);
    self->pPrivate->pDisplay = XOpenDisplay (NULL);

    if (self->pPrivate->pDisplay == NULL)
    {
        g_warning ("Failed to open X display");

        return;
    }

    self->pPrivate->pEngine = xkl_engine_get_instance (self->pPrivate->pDisplay);

    if (self->pPrivate->pEngine == NULL)
    {
        g_warning ("Failed to initialize libxklavier");

        return;
    }

    self->pPrivate->pConfigRec = xkl_config_rec_new ();

    if (self->pPrivate->pConfigRec == NULL)
    {
        g_warning ("Failed to create keyboard configuration record");

        return;
    }

    gboolean bConfigLoaded = xkl_config_rec_get_from_server (self->pPrivate->pConfigRec, self->pPrivate->pEngine);

    if (!bConfigLoaded)
    {
        g_warning ("Failed to retrieve initial keyboard configuration");

        return;
    }

    XklState *pState = xkl_engine_get_current_state (self->pPrivate->pEngine);

    if (pState != NULL && pState->group >= 0)
    {
        self->pPrivate->nLayout = pState->group;
    }
    else
    {
        self->pPrivate->nLayout = 0;
    }

    self->pPrivate->bReady = TRUE;
}
