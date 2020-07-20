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

#if defined _respawn_include_editor
  #endinput
#endif
#define _respawn_include_editor

#define EDITOR_SELECT_RADIUS 16.0

#define MENU_EDIT_ENABLE     "editmode_on"
#define MENU_EDIT_DISABLE    "editmode_off"
#define MENU_CREATE          "create_item"
#define MENU_MODIFY          "modify_item"
#define MENU_DELETE          "delete_item"
#define MENU_SAVE            "editmode_save"
#define MENU_DEBUG           "debug"
#define MENU_OPTIONS         "editmode_flags"

#define MENU_OPT_XMIRROR_ON  "x_mirror_on"
#define MENU_OPT_XMIRROR_OFF "x_mirror_off"
#define MENU_OPT_YMIRROR_ON  "y_mirror_on"
#define MENU_OPT_YMIRROR_OFF "y_mirror_off"
#define MENU_OPT_GRID_INC    "grid_increase"
#define MENU_OPT_GRID_DEC    "grid_decrease"

#define MENU_MODIFY_NUDGEUP "nudge_up"
#define MENU_MODIFY_NUDGEDN "nudge_dn"

#define MENU_DEBUG_CAPBASE_BLU  "base_cap_blu"
#define MENU_DEBUG_CAPBASE_RED  "base_cap_red"
#define MENU_DEBUG_CAPBASE_NONE "base_reset"

#define MENU_TITLE_OPTIONS   "Editor options"
#define MENU_TITLE_DEBUG     "Debug menu"
#define MENU_TITLE_MODIFY    "Modify items"

#define MENU_CREATE_BASE     "create_base"

#define GRID_SIZE_MAX        7
#define GRID_SIZE_MIN        1

int editor_gridsize = 6;

public void Editor_DisplayModifyMenu(int client) {

  if (IsValidClient(client)) {

    Menu menu = new Menu(Editor_ModifyMenu, MENU_ACTIONS_ALL);
    menu.SetTitle(MENU_TITLE_MODIFY);

    menu.AddItem(MENU_MODIFY_NUDGEUP, "Nudge up");
    menu.AddItem(MENU_MODIFY_NUDGEDN, "Nudge down");

    menu.Display(client, MENU_TIME_FOREVER);

  }

}

public void Editor_DisplayOptionsMenu(int client) {

  if (IsValidClient(client)) {

    Menu menu = new Menu(Editor_OptionsMenu, MENU_ACTIONS_ALL);
    menu.SetTitle(MENU_TITLE_OPTIONS);

    if (edit_mirror_x[client]) {
      menu.AddItem(MENU_OPT_XMIRROR_OFF, "Mirror X: ON");
    } else {
      menu.AddItem(MENU_OPT_XMIRROR_ON,  "Mirror X: OFF");
    }

    if (edit_mirror_y[client]) {
      menu.AddItem(MENU_OPT_YMIRROR_OFF, "Mirror Y: ON");
    } else {
      menu.AddItem(MENU_OPT_YMIRROR_ON,  "Mirror Y: OFF");
    }

    char gridopt[32];
    Format(gridopt, sizeof(gridopt), "grid++ (size: %d)", Editor_GridSize());
    menu.AddItem(MENU_OPT_GRID_INC, gridopt);
    menu.AddItem(MENU_OPT_GRID_DEC, "grid--");

    menu.Display(client, MENU_TIME_FOREVER);

  }

}

public void Editor_DisplayDebugMenu(int client) {

  if (IsValidClient(client)) {

    Menu menu = new Menu(Editor_DebugMenu, MENU_ACTIONS_ALL);
    menu.SetTitle(MENU_TITLE_DEBUG);

    menu.AddItem(MENU_DEBUG_CAPBASE_RED,  "Capture base: RED");
    menu.AddItem(MENU_DEBUG_CAPBASE_BLU,  "Capture base: BLU");
    menu.AddItem(MENU_DEBUG_CAPBASE_NONE, "Reset base");

    menu.Display(client, MENU_TIME_FOREVER);

  }

}

public int Editor_MainMenu(Menu menu, MenuAction action, int param1, int param2) {

  switch(action) {
    case MenuAction_Display: {
      Panel panel = view_as<Panel>(param2);
      panel.SetTitle("Arena: Respawn");
    }
    case MenuAction_DrawItem: {
      int style;
      char info[32];
      menu.GetItem(param2, info, sizeof(info), style);
      if (!GetConVarBool(cvar_cheats)) {
        return ITEMDRAW_DISABLED;
      }
      return style;
    }
    case MenuAction_Select: {
      char info[32];
      menu.GetItem(param2, info, sizeof(info));

      if (StrEqual(info, MENU_EDIT_ENABLE)) {
        edit_mode[param1] = true;
      } else if (StrEqual(info, MENU_EDIT_DISABLE)) {
        edit_mode[param1] = false;
      } else if (StrEqual(info, MENU_CREATE)) {
        Menu create_menu = new Menu(Editor_CreateMenu, MENU_ACTIONS_ALL);
        create_menu.SetTitle("Create item");
        create_menu.AddItem(MENU_CREATE_BASE, "Base");
        create_menu.Display(param1, MENU_TIME_FOREVER);
      } else if (StrEqual(info, MENU_MODIFY)) {
        Editor_DisplayModifyMenu(param1);
      } else if (StrEqual(info, MENU_DELETE)) {
        Editor_Delete(param1);
      } else if (StrEqual(info, MENU_SAVE)) {
        MapAdditions_SaveToConfig();
      } else if (StrEqual(info, MENU_DEBUG)) {
        Editor_DisplayDebugMenu(param1);
      } else if (StrEqual(info, MENU_OPTIONS)) {
        Editor_DisplayOptionsMenu(param1);
      }

    }
    case MenuAction_End: {
      delete menu;
    }
  }

  return 0;

}

public int Editor_CreateMenu(Menu menu, MenuAction action, int param1, int param2) {

  switch(action) {
    case MenuAction_Display: {
      Panel panel = view_as<Panel>(param2);
      panel.SetTitle("Create item");
    }
    case MenuAction_DrawItem: {
      int style;
      char info[32];
      menu.GetItem(param2, info, sizeof(info), style);
      int to_create = 1;
      if (Editor_InMirrorMode(param1)) {
        to_create++;
      }
      if (StrEqual(info, MENU_CREATE_BASE) && SpawnBase_Count() + to_create > SPAWNBASE_MAX) {
        return ITEMDRAW_DISABLED;
      }
      return style;
    }
    case MenuAction_Select: {
      char info[32];
      menu.GetItem(param2, info, sizeof(info));
      if (StrEqual(info, MENU_CREATE_BASE)) {
        float pos[3];
        bool success = Client_GetCursorPosition(param1, pos);
        if (success) {
          Editor_SnapToGrid(pos);
          SpawnBase_Create(pos);
          if (Editor_InMirrorMode(param1)) {
            Editor_MirroredPosition(param1, pos); // Should already be snapped to grid
            SpawnBase_Create(pos);
          }
        }
      }

    }
    case MenuAction_End: {
      delete menu;
    }
  }

  return 0;

}

public int Editor_ModifyMenu(Menu menu, MenuAction action, int param1, int param2) {

  switch(action) {
    case MenuAction_Display: {
      Panel panel = view_as<Panel>(param2);
      panel.SetTitle(MENU_TITLE_MODIFY);
    }
    case MenuAction_Select: {
      char info[32];
      menu.GetItem(param2, info, sizeof(info));
      if (StrEqual(info, MENU_MODIFY_NUDGEUP)) {
        Editor_Nudge(param1, 2);
      } else if (StrEqual(info, MENU_MODIFY_NUDGEDN)) {
        Editor_Nudge(param1, -2);
      }

    }
    case MenuAction_End: {
      delete menu;
    }
  }

  return 0;

}

public int Editor_OptionsMenu(Menu menu, MenuAction action, int param1, int param2) {

  switch(action) {
    case MenuAction_Display: {
      Panel panel = view_as<Panel>(param2);
      panel.SetTitle(MENU_TITLE_OPTIONS);
    }
    case MenuAction_DrawItem: {
      int style;
      char info[32];
      menu.GetItem(param2, info, sizeof(info), style);
      if (StrEqual(info, MENU_OPT_GRID_INC) && editor_gridsize >= GRID_SIZE_MAX) {
        return ITEMDRAW_DISABLED;
      } else if (StrEqual(info, MENU_OPT_GRID_DEC) && editor_gridsize <= GRID_SIZE_MIN) {
        return ITEMDRAW_DISABLED;
      }
      return style;
    }
    case MenuAction_Select: {
      char info[32];
      menu.GetItem(param2, info, sizeof(info));

      if (StrEqual(info, MENU_OPT_GRID_INC)) {
        editor_gridsize++;
      } else if (StrEqual(info, MENU_OPT_GRID_DEC)) {
        editor_gridsize--;
      } else if (StrEqual(info, MENU_OPT_XMIRROR_ON)) {
        edit_mirror_x[param1] = true;
      } else if (StrEqual(info, MENU_OPT_XMIRROR_OFF)) {
        edit_mirror_x[param1] = false;
      } else if (StrEqual(info, MENU_OPT_YMIRROR_ON)) {
        edit_mirror_y[param1] = true;
      } else if (StrEqual(info, MENU_OPT_YMIRROR_OFF)) {
        edit_mirror_y[param1] = false;
      }

      Editor_DisplayOptionsMenu(param1);
    }
    case MenuAction_End: {
      delete menu;
    }
  }

  return 0;

}

public int Editor_DebugMenu(Menu menu, MenuAction action, int param1, int param2) {

  switch(action) {
    case MenuAction_Display: {
      Panel panel = view_as<Panel>(param2);
      panel.SetTitle(MENU_TITLE_DEBUG);
    }
    case MenuAction_Select: {
      char info[32];
      menu.GetItem(param2, info, sizeof(info));

      if (StrEqual(info, MENU_DEBUG_CAPBASE_BLU)) {
        Editor_CapBaseAtCursor(param1, TFTeam_Blue);
      } else if (StrEqual(info, MENU_DEBUG_CAPBASE_RED)) {
        Editor_CapBaseAtCursor(param1, TFTeam_Red);
      } else if (StrEqual(info, MENU_DEBUG_CAPBASE_NONE)) {
        Editor_CapBaseAtCursor(param1, TFTeam_Unassigned);
      }
    }
    case MenuAction_End: {
      delete menu;
    }
  }

  return 0;

}

void Editor_CapBaseAtCursor(client, TFTeam team) {

  float pos[3];
  Client_GetCursorPosition(client, pos);
  ArrayList bases = CreateArray();
  SpawnBase_FindNearby(pos, EDITOR_SELECT_RADIUS, bases);
  if (Editor_InMirrorMode(client)) {
    Editor_MirroredPosition(client, pos);
    SpawnBase_FindNearby(pos, EDITOR_SELECT_RADIUS, bases);
  }
  if (bases.Length > 0) {
    if (team != TFTeam_Unassigned) {
      for (int i = 0; i < bases.Length; i++) {
        SpawnBase_Activate(bases.Get(i), team);
      }
    } else {
      for (int i = 0; i < bases.Length; i++) {
        SpawnBase_Disable(bases.Get(i));
      }
    }
  } else {
    Client_PrintToChat(client, false, "No base found!");
  }
  delete bases;

}

void Editor_SnapToGrid(float[] pos, bool snap_z = false) {

  int max = 2;
  if (snap_z) { max++; }

  float center[3];
  Game_MapCenter(center);

  for (int i = 0; i < max; i++) {
    pos[i] = pos[i] - center[i];
    pos[i] = RoundToNearest(pos[i] / Editor_GridSize()) * Editor_GridSize() + center[i];
  }

}

int Editor_GridSize() {

  return RoundToNearest(Pow(2.0, editor_gridsize + 0.0));

}

void Editor_DrawGrid(client) {

  float pos[3];
  float start_pos[3];
  float end_pos[3];
  int color[] = { 128, 128, 128, 255 };
  bool success = Client_GetCursorPosition(client, pos);
  if (!success) { return; }

  int client_pos_x = RoundToNearest(pos[0]);
  int client_pos_y = RoundToNearest(pos[1]);

  // Draw gridlines
  int display_size = Editor_GridSize() * 4;

  for (int x = -display_size; x <= display_size; x++) {
    if (RoundToNearest(client_pos_x + x - Game_MapCenterX()) % Editor_GridSize() == 0) {
      start_pos[0] = client_pos_x + x + 0.0;
      start_pos[1] = client_pos_y - display_size + 0.0;
      start_pos[2] = pos[2] + 8.0;
      end_pos[0] = start_pos[0];
      end_pos[1] = client_pos_y + display_size + 0.0;
      end_pos[2] = start_pos[2];
      TE_SetupBeamPoints(
        start_pos,
        end_pos,
        model_laser,
        model_halo,
        0,
        0,
        0.11,
        2.0,
        2.0,
        0,
        0.0,
        color,
        0
      );
      TE_SendToClient(client, 0.0);
    }
  }

  for (int y = -display_size; y <= display_size; y++) {
    if (RoundToNearest(client_pos_y + y - Game_MapCenterY()) % Editor_GridSize() == 0) {
      start_pos[0] = client_pos_x - display_size + 0.0;
      start_pos[1] = client_pos_y + y + 0.0;
      start_pos[2] = pos[2] + 8.0;
      end_pos[0] = client_pos_x + display_size + 0.0;
      end_pos[1] = start_pos[1];
      end_pos[2] = start_pos[2];
      TE_SetupBeamPoints(
        start_pos,
        end_pos,
        model_laser,
        model_halo,
        0,
        0,
        0.11,
        2.0,
        2.0,
        0,
        0.0,
        color,
        0
      );
      TE_SendToClient(client, 0.0);
    }
  }

  // Draw axes

  // X
  color = { 255, 0, 0, 255 };
  start_pos[0] = client_pos_x + 0.0;
  start_pos[1] = client_pos_y + 0.0;
  start_pos[2] = pos[2];
  end_pos[0] = client_pos_x + Editor_GridSize() + 0.0;
  end_pos[1] = start_pos[1];
  end_pos[2] = start_pos[2];
  TE_SetupBeamPoints(start_pos, end_pos, model_laser, model_halo,
    0, 0, 0.11, 2.0, 2.0, 0, 0.0, color, 0);
  TE_SendToClient(client, 0.0);

  // Y
  color = { 0, 255, 0, 255 };
  start_pos[0] = client_pos_x + 0.0;
  start_pos[1] = client_pos_y + 0.0;
  start_pos[2] = pos[2];
  end_pos[0] = start_pos[0];
  end_pos[1] = client_pos_y + Editor_GridSize() + 0.0;
  end_pos[2] = start_pos[2];
  TE_SetupBeamPoints(start_pos, end_pos, model_laser, model_halo,
    0, 0, 0.11, 2.0, 2.0, 0, 0.0, color, 0);
  TE_SendToClient(client, 0.0);

  // Z
  color = { 0, 0, 255, 255 };
  start_pos[0] = client_pos_x + 0.0;
  start_pos[1] = client_pos_y + 0.0;
  start_pos[2] = pos[2];
  end_pos[0] = start_pos[0];
  end_pos[1] = start_pos[1];
  end_pos[2] = pos[2] + Editor_GridSize() + 0.0;
  TE_SetupBeamPoints(start_pos, end_pos, model_laser, model_halo,
    0, 0, 0.11, 2.0, 2.0, 0, 0.0, color, 0);
  TE_SendToClient(client, 0.0);

}

void Editor_Delete(int client) {

  if (!IsValidClient(client)) { return; }

  // Figure out what the client is looking at.
  float pos[3];
  Client_GetCursorPosition(client, pos);

  // Find if there's anything to delete nearby.
  // TODO: DeletionRequest per-client trie to handle confirmation prompts.
  bool found = false;

  ArrayList bases = CreateArray();
  SpawnBase_FindNearby(pos, EDITOR_SELECT_RADIUS, bases);
  if (Editor_InMirrorMode(client)) {
    Editor_MirroredPosition(client, pos);
    SpawnBase_FindNearby(pos, EDITOR_SELECT_RADIUS, bases);
  }
  if (bases.Length > 0) {
    found = true;
    for (int i = 0; i < bases.Length; i++) {
      SpawnBase_Delete(bases.Get(i));
    }
  }
  delete bases;

  if (!found) {
    Client_PrintToChat(client, false, "Nothing found to delete!");
  }

}

void Editor_Nudge(int client, int amount) {

  if (!IsValidClient(client)) { return; }

  // Figure out what the client is looking at.
  float pos[3];
  Client_GetCursorPosition(client, pos);

  // Find if there's anything to nudge nearby.
  bool found = false;

  ArrayList bases = CreateArray();
  SpawnBase_FindNearby(pos, EDITOR_SELECT_RADIUS, bases);
  if (Editor_InMirrorMode(client)) {
    Editor_MirroredPosition(client, pos);
    SpawnBase_FindNearby(pos, EDITOR_SELECT_RADIUS, bases);
  }
  if (bases.Length > 0) {
    found = true;
    float origin[3];
    StringMap base;
    for (int i = 0; i < bases.Length; i++) {
      base = bases.Get(i);
      SpawnBase_Origin(base, origin);
      SpawnBase_Delete(base);
      origin[2] += amount;
      SpawnBase_Create(origin);
    }
  }
  delete bases;

  if (!found) {
    Client_PrintToChat(client, false, "Nothing found to nudge!");
  }

}

bool Editor_InMirrorMode(int client) {

  return edit_mirror_x[client] || edit_mirror_y[client];

}

void Editor_MirroredPosition(int client, float[3] position) {

  if (edit_mirror_x[client]) {
    position[0] = Game_MapCenterX() - (position[0] - Game_MapCenterX());
  }

  if (edit_mirror_y[client]) {
    position[1] = Game_MapCenterY() - (position[1] - Game_MapCenterY());
  }

}
