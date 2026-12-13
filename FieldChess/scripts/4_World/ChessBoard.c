class FC_Kit extends ItemBase
{
	protected bool m_FC_Unpacked;
	protected ref FC_Rules m_FC_SavedRules;

	void FC_SetRules(FC_Rules rules) { m_FC_SavedRules = rules; }

	override void OnStoreSave(ParamsWriteContext ctx)
	{
		super.OnStoreSave(ctx);
		if (!m_FC_SavedRules) m_FC_SavedRules = new FC_Rules;
		m_FC_SavedRules.Store(ctx);
	}

	override bool OnStoreLoad(ParamsReadContext ctx, int version)
	{
		if (!super.OnStoreLoad(ctx, version)) return false;
		FC_Rules restored = new FC_Rules;
		if (restored.Restore(ctx)) m_FC_SavedRules = restored;
		return true;
	}

	override bool IsDeployable() { return true; }
	override bool IsBasebuildingKit() { return true; }

	override void SetActions()
	{
		super.SetActions();
		AddAction(FC_ActionShowPlacement);
		AddAction(FC_ActionDeploy);
	}

	bool Unpack(PlayerBase player, vector position, vector orientation)
	{
		if (!GetGame().IsServer() || m_FC_Unpacked || player.GetItemInHands() != this) return false;
		m_FC_Unpacked = true;
		FC_Board board = FC_Board.Cast(GetGame().CreateObjectEx("FC_Board", position, ECE_NONE));
		if (!board)
		{
			m_FC_Unpacked = false;
			return false;
		}
		board.SetPosition(position);
		board.SetOrientation(orientation);
		board.FC_ImportRules(m_FC_SavedRules, GetHealth01("", "Health"));
		board.RefreshPieces();
		SetTakeable(false);
		GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(Delete, 1, false);
		return true;
	}
}

class FC_ActionShowPlacement extends ActionTogglePlaceObject
{
	void FC_ActionShowPlacement() { m_Text = "Поставить"; }

	override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
	{
		return !player.IsPlacingLocal() && super.ActionCondition(player, target, item);
	}
}

class FC_ActionDeploy extends ActionDeployObject
{
	void FC_ActionDeploy() { m_Text = "Поставить"; }

	override bool IsInstant() { return true; }
	override bool HasProgress() { return false; }
	override typename GetInputType() { return DefaultActionInput; }

	override void OnStartClient(ActionData action_data)
	{
		action_data.m_Player.PlacingCompleteLocal();
	}

	override void OnStartServer(ActionData action_data)
	{
		PlaceObjectActionData placement = PlaceObjectActionData.Cast(action_data);
		FC_Kit kit = FC_Kit.Cast(action_data.m_MainItem);
		if (!placement || !kit) return;

		PlayerBase player = action_data.m_Player;
		player.SetLocalProjectionPosition(placement.m_Position);
		player.SetLocalProjectionOrientation(placement.m_Orientation);
		player.PlacingStartServer(kit);
		Hologram hologram = player.GetHologramServer();
		if (hologram)
		{
			hologram.EvaluateCollision(kit);
			if (!hologram.IsColliding())
				kit.Unpack(player, hologram.GetProjectionPosition(), hologram.GetProjectionOrientation());
			player.PlacingCompleteServer();
		}
		if (!GetGame().IsMultiplayer()) player.PlacingCompleteLocal();
	}
	// Unpack owns the exchange. The vanilla end handlers also move or delete the kit.
	override void OnEndClient(ActionData action_data) {}
	override void OnEndServer(ActionData action_data) {}
}

modded class Hologram
{
	protected static const float FC_REACH_SQ = 6.25;
	protected float m_FC_LastLogAt = -3;
	protected string m_FC_LastReason;

	protected bool FC_IsChessProjection()
	{
		EntityAI projection = GetProjectionEntity();
		return projection && projection.IsKindOf("FC_Projection");
	}

	override protected vector GetProjectionEntityPosition(PlayerBase player)
	{
		if (!FC_IsChessProjection())
			return super.GetProjectionEntityPosition(player);

		vector from = GetGame().GetCurrentCameraPosition();
		float reach = 2.5 + vector.Distance(from, player.GetPosition());
		vector to = from + GetGame().GetCurrentCameraDirection() * reach;
		vector contact;
		m_FromAdjusted = from;
		if (FC_Raycast(from, to, contact) && vector.DistanceSq(player.GetPosition(), contact) <= FC_REACH_SQ)
		{
			SetIsFloating(false);
			return contact + "0 0.007 0";
		}
		SetIsFloating(true);
		return player.GetPosition() + player.GetDirection() * 1.2;
	}

	override vector AlignProjectionOnTerrain(float timeslice)
	{
		vector orientation = super.AlignProjectionOnTerrain(timeslice);
		if (FC_IsChessProjection())
			return Vector(orientation[0], 0, 0);
		return orientation;
	}

	override void EvaluateCollision(ItemBase action_item = null)
	{
		if (!FC_IsChessProjection())
		{
			super.EvaluateCollision(action_item);
			return;
		}

		EntityAI projection = GetProjectionEntity();
		vector pos = projection.GetPosition();
		if (IsFloating() || vector.DistanceSq(m_Player.GetPosition(), pos) > FC_REACH_SQ)
		{
			FC_PlacementBlocked("no surface within reach");
			return;
		}
		if (IsHidden() || IsCollidingPlayer() || !m_Player.CanPlaceItem(projection) || !IsPlacementPermitted())
		{
			FC_PlacementBlocked("placement unavailable here");
			return;
		}

		// Require support at the center, four edges and four corners of the board.
		// Proxy hits on furniture can lack a usable face normal; compare their heights instead.
		int supported;
		for (int row = -1; row <= 1; row++)
		{
			for (int col = -1; col <= 1; col++)
			{
				vector point = projection.ModelToWorld(Vector(col * 0.205, 0, row * 0.205));
				vector contact;
				if (FC_Raycast(point + "0 0.11 0", point - "0 0.09 0", contact) && Math.AbsFloat(pos[1] - contact[1]) <= 0.025)
					supported++;
			}
		}
		if (supported != 9)
		{
			FC_PlacementBlocked("board requires a level surface under all edges");
			return;
		}
		SetIsColliding(false);
	}

	protected bool FC_Raycast(vector from, vector to, out vector contact)
	{
		EntityAI projection = GetProjectionEntity();
		array<Object> ignored = {projection, m_Player, m_Parent};
		if (m_ProjectionTrigger) ignored.Insert(m_ProjectionTrigger);
		RaycastRVParams params = new RaycastRVParams(from, to, projection);
		array<ref RaycastRVResult> hits = new array<ref RaycastRVResult>;
		params.type = ObjIntersectView;
		if (DayZPhysics.RaycastRVProxy(params, hits, ignored) && hits.Count() > 0)
		{
			contact = hits[0].pos;
			return true;
		}
		hits.Clear();
		params.type = ObjIntersectFire;
		if (DayZPhysics.RaycastRVProxy(params, hits, ignored) && hits.Count() > 0)
		{
			contact = hits[0].pos;
			return true;
		}

		vector normal;
		int component;
		set<Object> objects = new set<Object>;
		return DayZPhysics.RaycastRV(from, to, contact, normal, component, objects, m_Player, projection, false, false, ObjIntersectGeom);
	}

	protected void FC_PlacementBlocked(string reason)
	{
		SetIsColliding(true);
		float now = GetGame().GetTickTime();
		if (reason != m_FC_LastReason && now - m_FC_LastLogAt >= 3)
		{
			Print("[FieldChess] Placement blocked: " + reason);
			m_FC_LastReason = reason;
			m_FC_LastLogAt = now;
		}
	}
}

modded class ModItemRegisterCallbacks
{
	override void RegisterOneHanded(DayZPlayerType pType, DayzPlayerItemBehaviorCfg pBehavior)
	{
		super.RegisterOneHanded(pType, pBehavior);
		pType.AddItemInHandsProfileIK("FC_Kit", "dz/anims/workspaces/player/player_main/player_main_1h.asi", pBehavior, "dz/anims/anm/player/ik/gear/cleaning_kit_wood.anm");
	}
}

modded class PlayerBase
{
	FC_Board m_FC_ServerBoard;
	FC_Board m_FC_ClientBoard;
	int m_FC_ClientSide;
	int m_FC_ClientSelection = -1;
	int m_FC_LegalLow;
	int m_FC_LegalHigh;

}

class FC_Board extends ItemBase
{
	static const int ENTER = 4741021;
	static const int LEAVE = 4741022;
	static const int CLICK = 4741023;
	static const int SELECT = 4741024;
	static const int MOVE_SOUND = 4741025;

	protected bool m_Solo;
	protected string m_SoloOwner;

	protected int m_Occupied;

	protected ref FC_Rules m_Rules;
	protected ref array<Object> m_Pieces = new array<Object>;
	protected ref array<int> m_Displayed = new array<int>;
	protected PlayerBase m_White;
	protected PlayerBase m_Black;
	protected bool m_Finished;
	protected float m_FC_KitHealth = 1.0;
	protected bool m_Folding;
	protected int m_Selected = -1;

	void FC_Board()
	{
		RegisterNetSyncVariableInt("m_Occupied", 0, 3);
		RegisterNetSyncVariableBool("m_Solo");

		m_Pieces.Resize(64);
		m_Displayed.Resize(64);
	}

	override void EEInit()
	{
		super.EEInit();
		SetTakeable(false);
		SetAllowDamage(false);
		if (!GetGame().IsServer()) return;
		if (!m_Rules) m_Rules = new FC_Rules;
		GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(RefreshPieces, 150, false);
		GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(CheckSeats, 500, true);
	}

	void FC_ImportRules(FC_Rules rules, float health)
	{
		if (!GetGame().IsServer()) return;
		if (rules) m_Rules = rules;
		else m_Rules = new FC_Rules;
		m_FC_KitHealth = Math.Clamp(health, 0, 1);
		m_Finished = m_Rules.Outcome() != FC_Rules.ONGOING;
	}

	override void OnStoreSave(ParamsWriteContext ctx)
	{
		super.OnStoreSave(ctx);
		ctx.Write(m_FC_KitHealth);
		if (!m_Rules) m_Rules = new FC_Rules;
		m_Rules.Store(ctx);
	}

	override bool OnStoreLoad(ParamsReadContext ctx, int version)
	{
		if (!super.OnStoreLoad(ctx, version)) return false;
		float health;
		FC_Rules restored = new FC_Rules;
		if (ctx.Read(health) && restored.Restore(ctx)) FC_ImportRules(restored, health);
		return true;
	}

	override void EEDelete(EntityAI parent)
	{
		if (GetGame() && GetGame().IsServer())
		{
			GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(RefreshPieces);
			GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(CheckSeats);
			m_Folding = true;
			Release(m_White);
			Release(m_Black);
			foreach (Object piece : m_Pieces)
				if (piece) GetGame().ObjectDelete(piece);
		}
		super.EEDelete(parent);
	}

	override bool CanPutInCargo(EntityAI parent) { return false; }
	override bool CanPutIntoHands(EntityAI parent) { return false; }

	vector CellPoint(float x, float z, float lift = 0)
	{
		float y = 0.034;
		if (MemoryPointExists("fc_surface"))
		{
			vector surface = GetMemoryPointPos("fc_surface");
			y = surface[1];
		}
		return ModelToWorld(Vector(x, y + lift, z));
	}

	vector CellCenter(int sq, float lift = 0)
	{
		int file = sq % 8;
		int rank = (sq - file) / 8;
		return CellPoint((file - 3.5) * 0.05, (rank - 3.5) * 0.05, lift);
	}

	void RefreshPieces()
	{
		if (!m_Rules) return;
		for (int sq = 0; sq < 64; sq++)
		{
			int p = m_Rules.cells[sq];
			if (m_Displayed[sq] == p && (p == 0 || m_Pieces[sq])) continue;
			if (m_Pieces[sq]) GetGame().ObjectDelete(m_Pieces[sq]);
			m_Pieces[sq] = null;
			m_Displayed[sq] = p;
			if (p == 0) continue;
			string color = "W";
			if (p < 0) color = "B";
			string type = "FC_" + color + Math.AbsInt(p).ToString();
			vector position = CellCenter(sq, 0.001);
			Object piece = GetGame().CreateObjectEx(type, position, ECE_KEEPHEIGHT | ECE_NOSURFACEALIGN | ECE_NOPERSISTENCY_WORLD | ECE_NOLIFETIME);
			if (!piece) continue;
			vector orientation = GetOrientation();
			if (p < 0) orientation[0] = orientation[0] + 180;
			piece.SetOrientation(orientation);
			piece.SetPosition(position);
			if (piece.MemoryPointExists("fc_foot"))
			{
				vector foot = piece.ModelToWorld(piece.GetMemoryPointPos("fc_foot"));
				piece.SetPosition(piece.GetPosition() + (position - foot));
			}
			m_Pieces[sq] = piece;
		}
	}

	int Approach(PlayerBase player)
	{
		vector pos = WorldToModel(player.GetPosition());
		if (Math.AbsFloat(pos[0]) > 1.05 || Math.AbsFloat(pos[1]) > 1.65 || Math.AbsFloat(pos[2]) > 1.7) return 0;
		if (pos[2] <= 0) return 1;
		return -1;
	}

	bool CanSit(PlayerBase player, bool solo = false)
	{
		if (m_Folding || !player || !player.IsAlive() || player.GetItemInHands() || player.IsUnconscious()) return false;
		if (solo && m_Occupied != 0) return false;
		if (!solo && m_Solo) return false;
		int side = Approach(player);
		if (side == 1) return (m_Occupied & 1) == 0;
		if (side == -1) return (m_Occupied & 2) == 0;
		return false;
	}

	bool CanFold() { return !m_Folding && m_Occupied == 0; }

	void ResetGame()
	{
		if (!GetGame().IsServer()) return;
		CheckSeats();
		if (!CanFold()) return;
		m_Rules = new FC_Rules;
		m_Finished = false;
		m_Selected = -1;
		m_Solo = false;
		m_SoloOwner = "";
		SetSynchDirty();
		RefreshPieces();
	}

void Fold()
	{
		if (!GetGame().IsServer()) return;
		CheckSeats();
		if (!CanFold()) return;
		m_Folding = true;
		FC_Kit kit = FC_Kit.Cast(GetGame().CreateObjectEx("FC_Kit", ModelToWorld("0 0.055 0"), ECE_CREATEPHYSICS));
		if (!kit)
		{
			m_Folding = false;
			return;
		}
		kit.FC_SetRules(m_Rules);
		kit.SetHealth01("", "Health", m_FC_KitHealth);
		Delete();
	}

	void Send(PlayerBase player, int message, int value)
	{
		if (!player) return;
		if (!GetGame().IsMultiplayer())
			ReceiveViewMessage(player, message, value);
		else if (player.GetIdentity())
			GetGame().RPCSingleParam(this, message, new Param1<int>(value), true, player.GetIdentity());
	}

	void SendSelection(PlayerBase player, int selected)
	{
		if (!player) return;
		int low = 0;
		int high = 0;
		if (selected >= 0)
		{
			for (int square = 0; square < 64; square++)
			{
				if (!m_Rules.Move(selected, square, 5, false)) continue;
				if (square < 32)
					low = low | (1 << square);
				else
					high = high | (1 << (square - 32));
			}
		}

		if (!GetGame().IsMultiplayer())
			SetClientSelection(player, selected, low, high);
		else if (player.GetIdentity())
			GetGame().RPCSingleParam(this, SELECT, new Param3<int, int, int>(selected, low, high), true, player.GetIdentity());
	}

	void SetClientSelection(PlayerBase player, int selected, int low, int high)
	{
		player.m_FC_ClientSelection = selected;
		player.m_FC_LegalLow = low;
		player.m_FC_LegalHigh = high;
	}

	void Sit(PlayerBase player, bool solo = false)
	{
		CheckSeats();
		if (!CanSit(player, solo) || player.m_FC_ServerBoard) return;
		if (solo)
		{
			string owner = "offline";
			if (GetGame().IsMultiplayer())
			{
				if (!player.GetIdentity()) return;
				owner = player.GetIdentity().GetId();
			}
			if (m_Solo && owner != m_SoloOwner) return;
			m_Solo = true;
			m_SoloOwner = owner;
		}
		int side = Approach(player);
		if (side == 1)
		{
			if (m_White) return;
			m_White = player;
		}
		else
		{
			if (m_Black) return;
			m_Black = player;
		}
		player.m_FC_ServerBoard = this;
		UpdateOccupancy();
		Send(player, ENTER, side);
		if (m_Finished) player.MessageStatus(FC_ResultText(m_Rules.Outcome()));
	}

	void UpdateOccupancy()
	{
		m_Occupied = 0;
		if (m_White) m_Occupied = m_Occupied | 1;
		if (m_Black) m_Occupied = m_Occupied | 2;
		SetSynchDirty();
	}

	bool SeatValid(PlayerBase player, int side)
	{
		return player && player.IsAlive() && !player.IsUnconscious() && !player.IsPlayerDisconnected() && Approach(player) == side;
	}

	void CheckSeats()
	{
		if ((m_Occupied & 1) != 0 && !SeatValid(m_White, 1)) Release(m_White);
		if ((m_Occupied & 2) != 0 && !SeatValid(m_Black, -1)) Release(m_Black);
	}

	void Release(PlayerBase player)
	{
		if (player)
		{
			player.m_FC_ServerBoard = null;
			Send(player, LEAVE, 0);
		}
		if (m_White == player) m_White = null;
		if (m_Black == player) m_Black = null;
		m_Selected = -1;
		SendSelection(m_White, -1);
		SendSelection(m_Black, -1);
		UpdateOccupancy();
		if (!m_Occupied)
		{
			m_Solo = false;
			m_SoloOwner = "";
			SetSynchDirty();
		}
		if (m_Finished && !m_Occupied && !m_Folding)
		{
			m_Rules = new FC_Rules;
			m_Finished = false;
			RefreshPieces();
		}
	}

	string FC_ResultText(int outcome)
	{
		switch (outcome)
		{
			case FC_Rules.WHITE_WON: return "Шахматы: мат. Белые победили.";
			case FC_Rules.BLACK_WON: return "Шахматы: мат. Чёрные победили.";
			case FC_Rules.STALEMATE: return "Шахматы: пат. Ничья.";
			case FC_Rules.REPETITION: return "Шахматы: ничья, троекратное повторение позиции.";
			case FC_Rules.DEAD_POSITION: return "Шахматы: ничья, недостаточно материала.";
			case FC_Rules.MOVE_LIMIT: return "Шахматы: ничья, 75 ходов без взятия или хода пешки.";
		}
		return "";
	}

	void FC_AnnounceResult(int outcome)
	{
		string message = FC_ResultText(outcome);
		if (message == "") return;
		if (m_White) m_White.MessageStatus(message);
		if (m_Black) m_Black.MessageStatus(message);
	}

	void HandleClick(PlayerBase player, int sq, int promotion)
	{
		CheckSeats();
		if ((!m_Solo && (!m_White || !m_Black)) || m_Finished || sq < 0 || sq >= 64) return;
		if (player != m_White && player != m_Black) return;
		int side = -1;
		if (player == m_White) side = 1;
		if (m_Rules.turn != side) return;

		if (sq == m_Selected)
			m_Selected = -1;
		else if (m_Rules.cells[sq] * side > 0)
			m_Selected = sq;
		else if (m_Selected >= 0 && m_Rules.Move(m_Selected, sq, promotion, true))
		{
			m_Selected = -1;
			RefreshPieces();
			int outcome = m_Rules.Outcome();
			m_Finished = outcome != FC_Rules.ONGOING;
			if (m_Finished) FC_AnnounceResult(outcome);
			if (GetGame().IsMultiplayer())
				GetGame().RPCSingleParam(this, MOVE_SOUND, new Param1<int>(sq), true);
			else
				PlayMoveSound(sq);
		}
		SendSelection(player, m_Selected);
	}

	override void OnRPC(PlayerIdentity sender, int rpc_type, ParamsReadContext ctx)
	{
		super.OnRPC(sender, rpc_type, ctx);
		if (rpc_type < ENTER || rpc_type > MOVE_SOUND) return;
		PlayerBase player;
		if (GetGame().IsServer() && (rpc_type == CLICK || rpc_type == LEAVE))
		{
			if (!sender) return;
			if (m_White && m_White.GetIdentity() && sender.GetId() == m_White.GetIdentity().GetId()) player = m_White;
			else if (m_Black && m_Black.GetIdentity() && sender.GetId() == m_Black.GetIdentity().GetId()) player = m_Black;
			if (!player) return;
			if (rpc_type == LEAVE)
			{
				Release(player);
				return;
			}
			Param2<int, int> click;
			if (ctx.Read(click)) HandleClick(player, click.param1, click.param2);
			return;
		}
		if (GetGame().IsDedicatedServer() || rpc_type == CLICK) return;
		if (rpc_type == MOVE_SOUND)
		{
			Param1<int> soundCell;
			if (ctx.Read(soundCell)) PlayMoveSound(soundCell.param1);
			return;
		}
		player = PlayerBase.Cast(GetGame().GetPlayer());
		if (rpc_type == SELECT)
		{
			Param3<int, int, int> selection;
			if (player && player.m_FC_ClientBoard == this && ctx.Read(selection))
				SetClientSelection(player, selection.param1, selection.param2, selection.param3);
			return;
		}
		Param1<int> value;
		if (!player || !ctx.Read(value)) return;
		ReceiveViewMessage(player, rpc_type, value.param1);
	}

	void PlayMoveSound(int square)
	{
		if (square < 0 || square >= 64) return;
		EffectSound sound = SEffectManager.PlaySound("FC_WoodMove_SoundSet", CellCenter(square));
		if (sound) sound.SetAutodestroy(true);
	}

	void ReceiveViewMessage(PlayerBase player, int rpc_type, int value)
	{
		if (rpc_type == ENTER)
		{
			player.m_FC_ClientBoard = this;
			player.m_FC_ClientSide = value;
			SetClientSelection(player, -1, 0, 0);
		}
		else if (player.m_FC_ClientBoard == this)
		{
			switch (rpc_type)
			{
				case LEAVE: player.m_FC_ClientBoard = null; break;
			}
		}
	}

	override void SetActions()
	{
		super.SetActions();
		AddAction(FC_ActionSit);
		AddAction(FC_ActionSolo);

AddAction(FC_ActionFold);
		AddAction(FC_ActionReset);
	}
}

class FC_ActionSit extends ActionInteractBase
{
	void FC_ActionSit()
	{
		m_Text = "Сесть за шахматы";
		m_StanceMask = DayZPlayerConstants.STANCEMASK_ERECT | DayZPlayerConstants.STANCEMASK_CROUCH;
	}

	override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
	{
		FC_Board board = FC_Board.Cast(target.GetObject());
		return board && board.CanSit(player);
	}

	override void OnExecuteServer(ActionData action_data)
	{
		FC_Board board = FC_Board.Cast(action_data.m_Target.GetObject());
		if (board) board.Sit(action_data.m_Player);
	}
}

class FC_ActionSolo extends FC_ActionSit
{
	void FC_ActionSolo() { m_Text = "Тест: сесть одному"; }

	override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
	{
		FC_Board board = FC_Board.Cast(target.GetObject());
		return board && board.CanSit(player, true);
	}

	override void OnExecuteServer(ActionData action_data)
	{
		FC_Board board = FC_Board.Cast(action_data.m_Target.GetObject());
		if (board) board.Sit(action_data.m_Player, true);
	}
}

class FC_ActionFold extends FC_ActionSit
{
	void FC_ActionFold() { m_Text = "Сложить шахматы"; }

	override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
	{
		FC_Board board = FC_Board.Cast(target.GetObject());
		return board && board.CanFold();
	}

	override void OnExecuteServer(ActionData action_data)
	{
		FC_Board board = FC_Board.Cast(action_data.m_Target.GetObject());
		if (board && vector.Distance(board.GetPosition(), action_data.m_Player.GetPosition()) < 2.2) board.Fold();
	}
}

class FC_ActionReset extends FC_ActionFold
{
	void FC_ActionReset() { m_Text = "Начать новую партию"; }

	override void OnExecuteServer(ActionData action_data)
	{
		FC_Board board = FC_Board.Cast(action_data.m_Target.GetObject());
		if (board && vector.Distance(board.GetPosition(), action_data.m_Player.GetPosition()) < 2.2)
			board.ResetGame();
	}
}

modded class ActionConstructor
{
	override void RegisterActions(TTypenameArray actions)
	{
		super.RegisterActions(actions);
		actions.Insert(FC_ActionShowPlacement);
		actions.Insert(FC_ActionDeploy);
		actions.Insert(FC_ActionSit);
		actions.Insert(FC_ActionSolo);

actions.Insert(FC_ActionFold);
		actions.Insert(FC_ActionReset);
	}
}
