#include <regex>

#define POPULATION_PATH		"scripts/population/"
#define MAP_PATH			"maps/"
#define MAP_REGEX			"^mvm_.*"

enum struct Map
{
	char sMapName[512];
	Handle hPopfiles;
}

Map
	g_iMaps[512];
	
int
	g_iMapCounter = 0;

public void MvM_GenerateMapData()
{
	if (g_iMapCounter != 0)
		return;
		
	int iReturn = 0;
	Handle hMapList = ReadMapList(INVALID_HANDLE, iReturn, "MvM", MAPLIST_FLAG_MAPSFOLDER|MAPLIST_FLAG_NO_DEFAULT);
	Handle hMvMRegex = CompileRegex(MAP_REGEX);
	
	for (int i = 0; i < GetArraySize(hMapList); i++)
	{
		GetArrayString(hMapList, i, g_iMaps[g_iMapCounter].sMapName, 512);
		if (MatchRegex(hMvMRegex,g_iMaps[g_iMapCounter].sMapName) > 0)
		{
			g_iMaps[g_iMapCounter].hPopfiles = CreateArray(512);
			g_iMapCounter++;
		}
	}
	
	LoadPopfiles();
}

public void LoadHardCodedPopfiles()
{
	AddPopfileToMap("mvm_bigrock");
	AddPopfileToMap("mvm_bigrock_advanced1");
	AddPopfileToMap("mvm_bigrock_advanced2");
	AddPopfileToMap("mvm_coaltown");
	AddPopfileToMap("mvm_coaltown_intermediate");
	AddPopfileToMap("mvm_coaltown_intermediate2");
	AddPopfileToMap("mvm_coaltown_advanced");
	AddPopfileToMap("mvm_coaltown_advanced2");
	AddPopfileToMap("mvm_decoy");
	AddPopfileToMap("mvm_decoy_intermediate");
	AddPopfileToMap("mvm_decoy_intermediate2");
	AddPopfileToMap("mvm_decoy_advanced");
	AddPopfileToMap("mvm_decoy_advanced2");
	AddPopfileToMap("mvm_decoy_advanced3");
	AddPopfileToMap("mvm_ghost_town");
	AddPopfileToMap("mvm_ghost_town_666");
	AddPopfileToMap("mvm_mannworks");
	AddPopfileToMap("mvm_mannworks_intermediate");
	AddPopfileToMap("mvm_mannworks_intermediate2");
	AddPopfileToMap("mvm_mannworks_advanced");
	AddPopfileToMap("mvm_mannworks_expert1");
	AddPopfileToMap("mvm_mannworks_ironman");
	AddPopfileToMap("mvm_mannhattan");
	AddPopfileToMap("mvm_mannhattan_advanced1");
	AddPopfileToMap("mvm_mannhattan_advanced2");
	AddPopfileToMap("mvm_rottenburg");
	AddPopfileToMap("mvm_rottenburg_advanced1");
	AddPopfileToMap("mvm_rottenburg_advanced2");
}

public void LoadPopfiles()
{
	if (!DirExists(POPULATION_PATH))
	{
		LoadHardCodedPopfiles();
		return;
	}
	
	Handle hPopfileDirectory = OpenDirectory(POPULATION_PATH);
	Handle hMvMRegex = CompileRegex(MAP_REGEX);
	
	char sFile[255];
	FileType ftFile;
	
	while (ReadDirEntry(hPopfileDirectory, sFile,sizeof(sFile), ftFile))
	{
		if (ftFile == FileType_File && MatchRegex(hMvMRegex, sFile) > 0)
		{
			sFile[strlen(sFile)-4] = 0;
			AddPopfileToMap(sFile);
		}
	}
}

public void AddPopfileToMap(char[] sFile)
{
	int iLongestMap = -1;
	int iLongestMapName = -1;
	
	for (int i = 0; i < g_iMapCounter; i++)
	{
		if (ReplaceString(sFile, strlen(sFile), g_iMaps[i].sMapName, g_iMaps[i].sMapName))
		{
			if (strlen(g_iMaps[i].sMapName) > iLongestMapName)
			{
				iLongestMap = i;
				iLongestMapName = strlen(g_iMaps[i].sMapName);
			}
		}
	}
	
	if (iLongestMap != -1)
		PushArrayString(g_iMaps[iLongestMap].hPopfiles, sFile);
	else
		LogMessage("No map found for %s", sFile);
}

stock Handle GetPopfilesForMap(char[] sMap = "", int iLen = 255)
{
	if (StrEqual(sMap, ""))
		GetCurrentMap(sMap, iLen);
		
	PrintToServer("Map: %s", sMap);
	for (int i = 0; i < g_iMapCounter; i++)
	{
		if (StrContains(g_iMaps[i].sMapName, sMap) != -1)
			return g_iMaps[i].hPopfiles;
	}
	
	return INVALID_HANDLE;
}