/**
 * Copyright © 2014-2017 awk
 *
 * This file is part of ARENA: RESPAWN.
 *
 * ARENA: RESPAWN is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published
 * by the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * ARENA: RESPAWN is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU Affero General Public License for more details.
 *
 * You should have received a copy of the GNU Affero General Public License
 * along with ARENA: RESPAWN.  If not, see <http://www.gnu.org/licenses/>.
 */

#if defined _respawn_include_commands
  #endinput
#endif
#define _respawn_include_commands

public Action Command_EditorMenu(int client, int args) {

  if (!IsValidClient(client)) { return Plugin_Handled; }

  Menu menu = new Menu(Editor_MainMenu, MENU_ACTIONS_ALL);
  menu.SetTitle("Edit Mode");
  if (edit_mode[client]) {
    menu.AddItem(MENU_EDIT_DISABLE, "Disable Edit Mode");
    menu.AddItem(MENU_CREATE, "Create");
    menu.AddItem(MENU_MODIFY, "Edit");
    menu.AddItem(MENU_DELETE, "Delete");
    menu.AddItem(MENU_SAVE, "Save");
    menu.AddItem(MENU_OPTIONS, "Options");
    menu.AddItem(MENU_DEBUG, "Debug");
  } else {
    menu.AddItem(MENU_EDIT_ENABLE, "Enable Edit Mode");
    menu.AddItem(MENU_DEBUG, "Debug");
  }
  menu.ExitButton = true;
  menu.Display(client, MENU_TIME_FOREVER);

  return Plugin_Handled;

}
