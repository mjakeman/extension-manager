/*
 * exm-extension-settings.c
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

#include "exm-extension-settings.h"

#define EXTENSIONS_SETTINGS_PATH "/org/gnome/shell/extensions/"

/*
 * Returns the dconf directories used by the extension installed in
 * @extension_dir, or NULL if there are none.
 *
 * Extensions can ship schemas for any path, including those of other
 * applications, so only directories below EXTENSIONS_SETTINGS_PATH are
 * returned.
 */
gchar **
exm_extension_settings_get_paths (const gchar *extension_dir)
{
    g_autoptr (GSettingsSchemaSource) source = NULL;
    g_autoptr (GStrvBuilder) builder = NULL;
    g_auto (GStrv) schema_ids = NULL;
    g_auto (GStrv) paths = NULL;
    g_autofree gchar *schemas_dir = NULL;

    if (extension_dir == NULL)
        return NULL;

    schemas_dir = g_build_filename (extension_dir, "schemas", NULL);
    source = g_settings_schema_source_new_from_directory (schemas_dir, NULL, FALSE, NULL);
    if (source == NULL)
        return NULL;

    builder = g_strv_builder_new ();
    g_settings_schema_source_list_schemas (source, FALSE, &schema_ids, NULL);

    for (gchar **id = schema_ids; *id != NULL; id++)
    {
        g_autoptr (GSettingsSchema) schema = g_settings_schema_source_lookup (source, *id, FALSE);
        const gchar *path = schema ? g_settings_schema_get_path (schema) : NULL;

        if (path != NULL &&
            g_str_has_prefix (path, EXTENSIONS_SETTINGS_PATH) &&
            g_str_has_suffix (path, "/") &&
            !g_str_equal (path, EXTENSIONS_SETTINGS_PATH))
            g_strv_builder_add (builder, path);
    }

    paths = g_strv_builder_end (builder);

    return paths[0] != NULL ? g_steal_pointer (&paths) : NULL;
}

/*
 * Resets everything below @paths, like `dconf reset -f` does.
 *
 * This talks to the dconf service instead of using GSettings because GSettings
 * is backed by a keyfile inside the Flatpak sandbox, and would never reach the
 * settings used by GNOME Shell.
 */
void
exm_extension_settings_reset_async (GDBusConnection     *connection,
                                    const gchar * const *paths,
                                    GAsyncReadyCallback  callback,
                                    gpointer             user_data)
{
    g_autoptr (GVariant) changes = NULL;
    g_autoptr (GBytes) bytes = NULL;
    GVariantBuilder builder;

    // A directory without a value means resetting all of its contents
    g_variant_builder_init (&builder, G_VARIANT_TYPE ("a{smv}"));
    for (; *paths != NULL; paths++)
        g_variant_builder_add (&builder, "{smv}", *paths, NULL);

    changes = g_variant_ref_sink (g_variant_builder_end (&builder));
    bytes = g_variant_get_data_as_bytes (changes);

    g_dbus_connection_call (connection,
                            "ca.desrt.dconf",
                            "/ca/desrt/dconf/Writer/user",
                            "ca.desrt.dconf.Writer",
                            "Change",
                            g_variant_new ("(@ay)", g_variant_new_from_bytes (G_VARIANT_TYPE_BYTESTRING, bytes, TRUE)),
                            G_VARIANT_TYPE ("(s)"),
                            G_DBUS_CALL_FLAGS_NONE,
                            -1,
                            NULL,
                            callback,
                            user_data);
}

gboolean
exm_extension_settings_reset_finish (GDBusConnection  *connection,
                                     GAsyncResult     *result,
                                     GError          **error)
{
    g_autoptr (GVariant) reply = g_dbus_connection_call_finish (connection, result, error);

    return reply != NULL;
}
