/*
 * exm-versions-dialog.c
 *
 * Copyright 2022 Matthew Jakeman <mjakeman26@outlook.co.nz>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "exm-versions-dialog.h"

#include "exm-config.h"
#include "web/model/exm-shell-versions.h"

#include <glib/gi18n.h>

struct _ExmVersionsDialog
{
    AdwDialog     parent_instance;

    GtkListBox   *version_list;
    GtkStack     *stack;
    GtkListBox   *more_list;
    AdwButtonRow *more_btn;
    gint          current_key;
    gint          installed_version;
};

G_DEFINE_FINAL_TYPE (ExmVersionsDialog, exm_versions_dialog, ADW_TYPE_DIALOG)

enum {
    SIGNAL_LOAD_MORE,
    N_SIGNALS
};

static guint signals[N_SIGNALS];

/* Version keys: major * 1000 + minor.
 * GNOME 40+ collapses to minor = 0 (e.g. GNOME 46 → key 46000).
 * GNOME 3.x keeps its minor    (e.g. GNOME 3.38 → key 3038).
 * This gives correct ascending order across both eras. */

static void
normalize (gint *major,
           gint *minor)
{
    if (*major >= 40)
        *minor = 0;
}

static gint
version_key (gint major,
             gint minor)
{
    return major * 1000 + minor;
}

static gchar *
format_version (gint major,
                gint minor)
{
    return major >= 40
        ? g_strdup_printf ("%d", major)
        : g_strdup_printf ("%d.%d", major, minor);
}

static gchar *
format_date (const gchar *created)
{
    GDateTime *dt = NULL;
    gchar     *result;

    if (!created)
        return NULL;

    dt = g_date_time_new_from_iso8601 (created, g_time_zone_new_utc ());

    if (!dt && strlen (created) >= 10)
    {
        gchar *padded = g_strdup_printf ("%.10sT00:00:00Z", created);
        dt = g_date_time_new_from_iso8601 (padded, g_time_zone_new_utc ());
        g_free (padded);
    }

    if (!dt)
        return NULL;

    result = g_date_time_format (dt, "%x");
    g_date_time_unref (dt);
    return result;
}

static gint
sort_version_list (GtkListBoxRow *row_a,
                   GtkListBoxRow *row_b,
                   gpointer       user_data G_GNUC_UNUSED)
{
    gint v_a = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (row_a), "version"));
    gint v_b = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (row_b), "version"));

    return v_b - v_a;  /* descending: newest first */
}

static void
update_installed_icon (ExmVersionsDialog *self,
                       GtkListBoxRow     *row)
{
    GtkWidget *icon = g_object_get_data (G_OBJECT (row), "installed-icon");
    gint version = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (row), "version"));

    gboolean installed = self->installed_version > 0 && version == self->installed_version;

    gtk_widget_set_visible (icon, installed);
}

static void
on_more_btn_activated (AdwButtonRow      *btn G_GNUC_UNUSED,
                       ExmVersionsDialog *self)
{
    gtk_widget_set_sensitive (GTK_WIDGET (self->more_btn), FALSE);
    g_signal_emit (self, signals[SIGNAL_LOAD_MORE], 0);
}

static GtkWidget *
create_label (const gchar *text)
{
    GtkWidget *label = gtk_label_new (text);

    gtk_label_set_xalign (GTK_LABEL (label), 0);
    gtk_label_set_wrap (GTK_LABEL (label), TRUE);
    gtk_label_set_wrap_mode (GTK_LABEL (label), PANGO_WRAP_WORD_CHAR);

    return label;
}

ExmVersionsDialog *
exm_versions_dialog_new ()
{
    return g_object_new (EXM_TYPE_VERSIONS_DIALOG, NULL);
}

void
exm_versions_dialog_set_current_version (ExmVersionsDialog *self,
                                         const gchar       *shell_version)
{
    gchar **parts;
    gint    major, minor;

    if (!shell_version)
        return;

    parts = g_strsplit (shell_version, ".", 2);
    if (!parts || !parts[0])
    {
        g_strfreev (parts);
        return;
    }

    major = atoi (parts[0]);
    minor = parts[1] ? atoi (parts[1]) : 0;
    g_strfreev (parts);

    normalize (&major, &minor);
    self->current_key = version_key (major, minor);
}

void
exm_versions_dialog_add_release (ExmVersionsDialog *self,
                                  gint               version,
                                  const gchar       *version_name,
                                  const gchar       *created,
                                  ExmShellVersions  *shell_versions)
{
    GtkWidget    *row;
    GtkWidget    *row_box;
    GtkWidget    *title_label;
    GtkWidget    *subtitle_label = NULL;
    GtkWidget    *content_box;
    AdwWrapBox   *wrap_box;
    GtkWidget    *icon;
    GHashTable   *seen;
    gchar        *title;
    gchar        *subtitle;

    gboolean has_name = version_name && *version_name;
    gchar   *date     = format_date (created);

    title = has_name ? g_strdup (version_name) : g_strdup_printf ("%d", version);

    if (has_name && date)
        subtitle = g_strdup_printf ("v%d · %s", version, date);
    else if (has_name)
        subtitle = g_strdup_printf ("v%d", version);
    else
        subtitle = g_steal_pointer (&date);

    g_free (date);

    content_box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_hexpand (content_box, TRUE);

    title_label = create_label (title);
    gtk_box_append (GTK_BOX (content_box), title_label);
    g_free (title);

    if (subtitle)
    {
        subtitle_label = create_label (subtitle);

        gtk_widget_add_css_class (subtitle_label, "dimmed");
        gtk_widget_add_css_class (subtitle_label, "caption");
        gtk_box_append (GTK_BOX (content_box), subtitle_label);
        g_free (subtitle);
    }

    wrap_box = ADW_WRAP_BOX (adw_wrap_box_new ());
    adw_wrap_box_set_child_spacing (wrap_box, 4);
    adw_wrap_box_set_line_spacing (wrap_box, 4);
    gtk_widget_set_margin_top (GTK_WIDGET (wrap_box), 6);
    gtk_box_append (GTK_BOX (content_box), GTK_WIDGET (wrap_box));

    seen = g_hash_table_new (g_direct_hash, g_direct_equal);

    if (shell_versions)
    {
        for (GList *l = shell_versions->versions; l != NULL; l = l->next)
        {
            Entry     *entry = l->data;
            gint       maj = entry->major;
            gint       min = entry->minor;
            gint       key;
            gchar     *label_text;
            GtkWidget *label;

            normalize (&maj, &min);
            key = version_key (maj, min);

            if (g_hash_table_contains (seen, GINT_TO_POINTER (key)))
                continue;

            g_hash_table_add (seen, GINT_TO_POINTER (key));

            label_text = format_version (maj, min);
            label = gtk_label_new (label_text);
            g_free (label_text);

            gtk_widget_add_css_class (label, "version-label");
            if (key == self->current_key)
                gtk_widget_add_css_class (label, "current");

            adw_wrap_box_append (wrap_box, label);
        }
    }

    g_hash_table_unref (seen);

    icon = gtk_image_new_from_icon_name ("supported-symbolic");
    gtk_image_set_pixel_size (GTK_IMAGE (icon), 24);
    gtk_widget_set_valign (icon, GTK_ALIGN_CENTER);
    gtk_widget_add_css_class (icon, "accent");
    // Translators: Tooltip on the installed-version indicator in the versions dialog
    gtk_widget_set_tooltip_text (icon, _("Installed Version"));

    row_box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_widget_add_css_class (row_box, "version-row");
    gtk_box_append (GTK_BOX (row_box), content_box);
    gtk_box_append (GTK_BOX (row_box), icon);

    row = gtk_list_box_row_new ();
    gtk_list_box_row_set_activatable (GTK_LIST_BOX_ROW (row), FALSE);
    gtk_list_box_row_set_child (GTK_LIST_BOX_ROW (row), row_box);

    gtk_accessible_update_relation (GTK_ACCESSIBLE (row),
                                    GTK_ACCESSIBLE_RELATION_LABELLED_BY, title_label, NULL,
                                    -1);
    if (subtitle_label)
        gtk_accessible_update_relation (GTK_ACCESSIBLE (row),
                                        GTK_ACCESSIBLE_RELATION_DESCRIBED_BY, subtitle_label, NULL,
                                        -1);

    g_object_set_data (G_OBJECT (row), "version", GINT_TO_POINTER (version));
    g_object_set_data (G_OBJECT (row), "installed-icon", icon);
    update_installed_icon (self, GTK_LIST_BOX_ROW (row));

    gtk_list_box_append (self->version_list, row);
    gtk_stack_set_visible_child_name (self->stack, "list");
}

void
exm_versions_dialog_set_installed_version (ExmVersionsDialog *self,
                                            gint               version)
{
    GtkListBoxRow *row;

    self->installed_version = version;

    for (gint i = 0; (row = gtk_list_box_get_row_at_index (self->version_list, i)) != NULL; i++)
        update_installed_icon (self, row);
}

void
exm_versions_dialog_set_compatible_release (ExmVersionsDialog *self,
                                             gint               version)
{
    GtkListBoxRow *row;

    for (gint i = 0; (row = gtk_list_box_get_row_at_index (self->version_list, i)) != NULL; i++)
    {
        if (GPOINTER_TO_INT (g_object_get_data (G_OBJECT (row), "version")) == version)
            break;
    }
}

void
exm_versions_dialog_finish (ExmVersionsDialog *self,
                             gboolean           has_more)
{
    if (g_strcmp0 (gtk_stack_get_visible_child_name (self->stack), "list") != 0)
        gtk_stack_set_visible_child_name (self->stack, "empty");

    gtk_widget_set_visible (GTK_WIDGET (self->more_list), has_more);
    gtk_widget_set_sensitive (GTK_WIDGET (self->more_btn), TRUE);
}

static void
exm_versions_dialog_class_init (ExmVersionsDialogClass *klass)
{
    GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

    gtk_widget_class_set_template_from_resource (widget_class,
        g_strdup_printf ("%s/exm-versions-dialog.ui", RESOURCE_PATH));

    gtk_widget_class_bind_template_child (widget_class, ExmVersionsDialog, version_list);
    gtk_widget_class_bind_template_child (widget_class, ExmVersionsDialog, stack);
    gtk_widget_class_bind_template_child (widget_class, ExmVersionsDialog, more_list);
    gtk_widget_class_bind_template_child (widget_class, ExmVersionsDialog, more_btn);

    gtk_widget_class_bind_template_callback (widget_class, on_more_btn_activated);

    signals[SIGNAL_LOAD_MORE] = g_signal_new ("load-more",
                                               G_TYPE_FROM_CLASS (klass),
                                               G_SIGNAL_RUN_LAST,
                                               0, NULL, NULL, NULL,
                                               G_TYPE_NONE, 0);
}

static void
exm_versions_dialog_init (ExmVersionsDialog *self)
{
    gtk_widget_init_template (GTK_WIDGET (self));

    self->current_key = -1;

    gtk_list_box_set_sort_func (self->version_list, sort_version_list, NULL, NULL);
}
