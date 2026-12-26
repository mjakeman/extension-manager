/*
 * exm-extension-settings.h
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

#pragma once

#include <gio/gio.h>

G_BEGIN_DECLS

gchar    **exm_extension_settings_get_paths    (const gchar          *extension_dir);
void       exm_extension_settings_reset_async  (GDBusConnection      *connection,
                                                const gchar * const  *paths,
                                                GAsyncReadyCallback   callback,
                                                gpointer              user_data);
gboolean   exm_extension_settings_reset_finish (GDBusConnection      *connection,
                                                GAsyncResult         *result,
                                                GError              **error);

G_END_DECLS
