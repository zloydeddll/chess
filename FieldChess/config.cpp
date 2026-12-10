class CfgPatches
{
	class FieldChess
	{
		units[] = {"FC_Kit","FC_Board"};
		weapons[] = {};
		requiredVersion = 0.1;
		requiredAddons[] = {"DZ_Data","DZ_Gear_Tools","DZ_Gear_Camping","DZ_Scripts"};
	};
};
class CfgMods
{
	class FieldChess
	{
		dir = "FieldChess";
		name = "Field Chess";
		type = "mod";
		dependencies[] = {"World","Mission"};
		class defs
		{
			class worldScriptModule { value = ""; files[] = {"FieldChess/scripts/4_World"}; };
			class missionScriptModule { value = ""; files[] = {"FieldChess/scripts/5_Mission"}; };
		};
	};
};
class CfgVehicles
{
	class Inventory_Base;
	class FC_Kit: Inventory_Base
	{
		scope = 2;
		displayName = "Походные шахматы";
		descriptionShort = "Складной деревянный набор шахмат. Разложите его на ровной поверхности.";
		model = "\FieldChess\data\kit.p3d";
		weight = 900;
		itemSize[] = {3,2};
		rotationFlags = 17;
		physLayer = "item_small";
		itemBehaviour = 2;
		soundImpactType = "wood";
		projectionTypename = "FC_Projection";
		class DamageSystem
		{
			class GlobalHealth
			{
				class Health { hitpoints = 150; healthLevels[] = {{1,{}},{0, {}}}; };
			};
		};
	};
	class FC_Projection: FC_Kit
	{
		scope = 1;
		model = "\FieldChess\data\projection.p3d";
		hiddenSelections[] = {"camo"};
		hologramMaterial = "ghost";
		hologramMaterialPath = "FieldChess\data";
		projectionTypename = "";
		alignHologramToTerain = 0;
		slopeTolerance = 0.12;
	};
	class FC_Board: Inventory_Base
	{
		scope = 2;
		displayName = "Походные шахматы";
		descriptionShort = "Раскрытая шахматная доска.";
		model = "\FieldChess\data\board.p3d";
		weight = 900;
		itemSize[] = {6,6};
		carveNavmesh = 0;
		physLayer = "item_large";
	};
	class FC_Piece: Inventory_Base
	{
		scope = 1;
		displayName = "Chess piece";
		weight = 20;
		itemSize[] = {1,1};
		carveNavmesh = 0;
	};
	class FC_W1: FC_Piece { model = "\FieldChess\data\w1.p3d"; };
	class FC_W2: FC_Piece { model = "\FieldChess\data\w2.p3d"; };
	class FC_W3: FC_Piece { model = "\FieldChess\data\w3.p3d"; };
	class FC_W4: FC_Piece { model = "\FieldChess\data\w4.p3d"; };
	class FC_W5: FC_Piece { model = "\FieldChess\data\w5.p3d"; };
	class FC_W6: FC_Piece { model = "\FieldChess\data\w6.p3d"; };
	class FC_B1: FC_Piece { model = "\FieldChess\data\b1.p3d"; };
	class FC_B2: FC_Piece { model = "\FieldChess\data\b2.p3d"; };
	class FC_B3: FC_Piece { model = "\FieldChess\data\b3.p3d"; };
	class FC_B4: FC_Piece { model = "\FieldChess\data\b4.p3d"; };
	class FC_B5: FC_Piece { model = "\FieldChess\data\b5.p3d"; };
	class FC_B6: FC_Piece { model = "\FieldChess\data\b6.p3d"; };
	class FC_LegalMarker: FC_Piece
	{
		model = "\FieldChess\data\legal_marker.p3d";
	};
	class FC_Marker: FC_Piece
	{
		model = "\FieldChess\data\marker.p3d";
	};
};



class CfgSoundShaders
{
	class FC_WoodMove_SoundShader
	{
		samples[] = {{"FieldChess\data\chess_move", 1}};
		volume = 0.75;
		range = 8;
	};
};

class CfgSoundSets
{
	class FC_WoodMove_SoundSet
	{
		soundShaders[] = {"FC_WoodMove_SoundShader"};
		volumeFactor = 1;
		spatial = 1;
		doppler = 0;
	};
};
