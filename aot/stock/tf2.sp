/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
**/

stock int TF2_GetObjectiveResource()
{
	static int iRefObj = 0;
	
	if (iRefObj != 0)
	{
		int iObj = EntRefToEntIndex(iRefObj);
		if (iObj > MaxClients)
			return iObj;
		
		iRefObj = 0;
	}
	
	int iObj = FindEntityByClassname(MaxClients+1, "tf_objective_resource");
	if (iObj > MaxClients)
		iRefObj = EntIndexToEntRef(iObj);
	
	return iObj;
}