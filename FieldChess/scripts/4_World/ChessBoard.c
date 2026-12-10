class FC_Kit extends ItemBase
{
	protected bool m_FC_Unpacked;

	override bool IsDeployable() { return true; }
	override bool IsBasebuildingKit() { return true; }
	override bool PlacementCanBeRotated() { return false; }

	override void SetActions()
	{
		super.SetActions();
		AddAction(ActionTogglePlaceObject);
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
		board.RefreshPieces();
		SetTakeable(false);
		GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(Delete, 1, false);
		return true;
	}
}

class FC_ActionDeploy extends ActionDeployObject
{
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

modded class ModItemRegisterCallbacks
{
	override void RegisterOneHanded(DayZPlayerType pType, DayzPlayerItemBehaviorCfg pBehavior)
	{
		super.RegisterOneHanded(pType, pBehavior);
		pType.AddItemInHandsProfile("FC_Kit", "dz/anims/workspaces/player/player_main/player_main_1h.asi", pBehavior);
	}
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
		if (IsHidden() || !m_Player.CanPlaceItem(projection) || !IsPlacementPermitted())
		{
			FC_PlacementBlocked("placement unavailable here");
			return;
		}

		// Compare actual hit heights. Proxy hits on furniture can lack a usable face normal.
		int supported;
		for (int i = 0; i < 5; i++)
		{
			vector offset = "0 0 0";
			switch (i)
			{
				case 1: offset = "0.12 0 0"; break;
				case 2: offset = "-0.12 0 0"; break;
				case 3: offset = "0 0 0.12"; break;
				case 4: offset = "0 0 -0.12"; break;
			}
			vector point = projection.ModelToWorld(offset);
			vector contact;
			if (FC_Raycast(point + "0 0.11 0", point - "0 0.09 0", contact) && Math.AbsFloat(pos[1] - contact[1]) <= 0.038)
				supported++;
		}
		if (supported < 3)
		{
			FC_PlacementBlocked("surface height inconsistent under board");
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

class FC_Piece extends ItemBase
{
	override void SetActions()
	{
		super.SetActions();
		AddAction(FC_ActionAimCell);
	}

	override bool CanPutInCargo(EntityAI parent) { return false; }
	override bool CanPutIntoHands(EntityAI parent) { return false; }
	override bool CanObstruct() { return false; }
}

modded class PlayerBase
{
	FC_Board m_FC_ServerBoard;
	FC_Board m_FC_ClientBoard;
	int m_FC_ClientSide;
	int m_FC_ClientSelection = -1;
	bool m_FC_ClientAim;
	bool m_FC_ServerAim;
}

class FC_Board extends ItemBase
{
	static const int ENTER = 4741021;
	static const int LEAVE = 4741022;
	static const int CLICK = 4741023;
	static const int SELECT = 4741024;
	static const int NOTICE = 4741025;

	protected bool m_Solo;
	protected string m_SoloOwner;

	protected int m_Occupied;
	protected int m_AimSeat;
	protected ref FC_Rules m_Rules;
	protected ref array<FC_Piece> m_Pieces = new array<FC_Piece>;
	protected ref array<int> m_Displayed = new array<int>;
	protected PlayerBase m_White;
	protected PlayerBase m_Black;
	protected bool m_Finished;
	protected bool m_Folding;
	protected int m_Selected = -1;

	void FC_Board()
	{
		RegisterNetSyncVariableInt("m_Occupied", 0, 3);
		RegisterNetSyncVariableBool("m_Solo");
		RegisterNetSyncVariableInt("m_AimSeat", -1, 1);
		m_Pieces.Resize(64);
		m_Displayed.Resize(64);
	}

	override void EEInit()
	{
		super.EEInit();
		SetTakeable(false);
		SetAllowDamage(false);
		if (!GetGame().IsServer()) return;
		m_Rules = new FC_Rules;
		GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(RefreshPieces, 150, false);
		GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(CheckSeats, 500, true);
	}

	override void EEDelete(EntityAI parent)
	{
		if (GetGame() && GetGame().IsServer())
		{
			GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(RefreshPieces);
			GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(CheckSeats);
			Release(m_White);
			Release(m_Black);
			foreach (FC_Piece piece : m_Pieces)
				if (piece) GetGame().ObjectDelete(piece);
		}
		super.EEDelete(parent);
	}

	override bool CanPutInCargo(EntityAI parent) { return false; }
	override bool CanPutIntoHands(EntityAI parent) { return false; }

	vector CellCenter(int sq)
	{
		int file = sq % 8;
		int rank = sq / 8;
		return ModelToWorld(Vector((file - 3.5) * 0.05, 0.036, (rank - 3.5) * 0.05));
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
			FC_Piece piece = FC_Piece.Cast(GetGame().CreateObjectEx(type, CellCenter(sq), ECE_NOPERSISTENCY_WORLD | ECE_NOLIFETIME | ECE_CREATEPHYSICS));
			if (!piece) continue;
			vector orientation = GetOrientation();
			if (p < 0) orientation[0] = orientation[0] + 180;
			piece.SetPosition(CellCenter(sq));
			piece.SetOrientation(orientation);
			piece.SetAllowDamage(false);
			piece.SetTakeable(false);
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
		if (m_Folding || !player || player.GetItemInHands() || player.IsUnconscious()) return false;
		if (solo && m_Occupied != 0) return false;
		if (!solo && m_Solo) return false;
		int side = Approach(player);
		if (side == 1) return (m_Occupied & 1) == 0;
		if (side == -1) return (m_Occupied & 2) == 0;
		return false;
	}

	bool CanFold() { return !m_Folding && m_Occupied == 0; }

	bool CanAimAtBoard(PlayerBase player)
	{
		return m_AimSeat != 0 && m_AimSeat == Approach(player);
	}

	void Fold()
	{
		CheckSeats();
		if (!CanFold()) return;
		m_Folding = true;
		if (GetGame().CreateObjectEx("FC_Kit", ModelToWorld("0 0.055 0"), ECE_CREATEPHYSICS))
			Delete();
		else
			m_Folding = false;
	}

	void Send(PlayerBase player, int message, int value)
	{
		if (!player) return;
		if (!GetGame().IsMultiplayer())
			ReceiveViewMessage(player, message, value);
		else if (player.GetIdentity())
			GetGame().RPCSingleParam(this, message, new Param1<int>(value), true, player.GetIdentity());
	}

	void Sit(PlayerBase player, bool solo = false, bool aim = false)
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
		player.m_FC_ServerAim = aim;
		if (aim) m_AimSeat = side;
		UpdateOccupancy();
		if (aim)
		{
			Send(player, ENTER, side * 2);
			Send(player, NOTICE, 8);
		}
		else Send(player, ENTER, side);
		if (solo && !aim)
			Send(player, NOTICE, 5);
		else if (!solo && (!m_White || !m_Black))
			Send(player, NOTICE, 7);
		else if (!solo)
		{
			Send(m_White, NOTICE, 1);
			Send(m_Black, NOTICE, 1);
		}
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
			if (player.m_FC_ServerAim) m_AimSeat = 0;
			player.m_FC_ServerAim = false;
			Send(player, LEAVE, 0);
		}
		if (m_White == player)
		{
			m_White = null;
			if (m_AimSeat == 1) m_AimSeat = 0;
		}
		if (m_Black == player)
		{
			m_Black = null;
			if (m_AimSeat == -1) m_AimSeat = 0;
		}
		m_Selected = -1;
		Send(m_White, SELECT, -1);
		Send(m_Black, SELECT, -1);
		UpdateOccupancy();
		if (m_Finished && !m_Occupied)
		{
			m_Rules = new FC_Rules;
			m_Finished = false;
			RefreshPieces();
		}
	}

	void HandleClick(PlayerBase player, int sq, int promotion)
	{
		CheckSeats();
		if ((!m_Solo && (!m_White || !m_Black)) || m_Finished || sq < 0 || sq >= 64) return;
		if (player != m_White && player != m_Black) return;
		int side = -1;
		if (player == m_White) side = 1;
		if (m_Rules.turn != side)
		{
			if (m_Solo) Send(player, NOTICE, 6);
			return;
		}

		if (sq == m_Selected)
			m_Selected = -1;
		else if (m_Rules.cells[sq] * side > 0)
			m_Selected = sq;
		else if (m_Selected >= 0 && m_Rules.Move(m_Selected, sq, promotion, true))
		{
			m_Selected = -1;
			RefreshPieces();
			int notice = 0;
			if (!m_Rules.HasMove())
			{
				notice = 3;
				if (m_Rules.InCheck(m_Rules.turn)) notice = 4;
			}
			else if (m_Rules.quiet >= 150) notice = 3;
			else if (m_Rules.InCheck(m_Rules.turn)) notice = 2;
			if (notice >= 3) m_Finished = true;
			Send(m_White, NOTICE, notice);
			Send(m_Black, NOTICE, notice);
		}
		Send(player, SELECT, m_Selected);
	}

	override void OnRPC(PlayerIdentity sender, int rpc_type, ParamsReadContext ctx)
	{
		super.OnRPC(sender, rpc_type, ctx);
		if (rpc_type < ENTER || rpc_type > NOTICE) return;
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
		player = PlayerBase.Cast(GetGame().GetPlayer());
		Param1<int> value;
		if (!player || !ctx.Read(value)) return;
		ReceiveViewMessage(player, rpc_type, value.param1);
	}

	void ReceiveViewMessage(PlayerBase player, int rpc_type, int value)
	{
		if (rpc_type == ENTER)
		{
			player.m_FC_ClientBoard = this;
			player.m_FC_ClientAim = Math.AbsInt(value) == 2;
			player.m_FC_ClientSide = 1;
			if (value < 0) player.m_FC_ClientSide = -1;
			player.m_FC_ClientSelection = -1;
			if (!player.m_FC_ClientAim)
				player.GetEmoteManager().CreateEmoteCBFromMenu(EmoteConstants.ID_EMOTE_SITA);
		}
		else if (player.m_FC_ClientBoard == this)
		{
			switch (rpc_type)
			{
				case LEAVE:
					player.m_FC_ClientBoard = null;
					player.m_FC_ClientAim = false;
					break;
				case SELECT: player.m_FC_ClientSelection = value; break;
				case NOTICE:
					switch (value)
					{
						case 1: player.MessageStatus("Белые ходят первыми. ЛКМ — фигура и клетка. ПКМ — встать."); break;
						case 2: player.MessageStatus("Check."); break;
						case 3: player.MessageStatus("Draw."); break;
						case 4: player.MessageStatus("Checkmate."); break;
						case 5: player.MessageStatus("Тестовая партия. ПКМ — встать и перейти на другую сторону."); break;
						case 6: player.MessageStatus("Сейчас ход с другой стороны доски."); break;
						case 7: player.MessageStatus("Ждём второго игрока. Для игры одному выберите одиночный тест."); break;
						case 8: player.MessageStatus("Наведите прицел на клетку и выберите «Сыграть клетку»."); break;
					}
					break;
			}
		}
	}

	override void SetActions()
	{
		super.SetActions();
		AddAction(FC_ActionSit);
		AddAction(FC_ActionSolo);
		AddAction(FC_ActionAimSolo);
		AddAction(FC_ActionAimCell);
		AddAction(FC_ActionAimLeave);
		AddAction(FC_ActionFold);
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

class FC_ActionAimSolo extends FC_ActionSolo
{
	void FC_ActionAimSolo() { m_Text = "Тест: играть прицелом"; }

	override void OnExecuteServer(ActionData action_data)
	{
		FC_Board board = FC_Board.Cast(action_data.m_Target.GetObject());
		if (board) board.Sit(action_data.m_Player, true, true);
	}
}

class FC_ActionAimCell extends FC_ActionSit
{
	void FC_ActionAimCell() { m_Text = "Сыграть клетку"; }

	override bool IsInstant() { return true; }

	override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
	{
		FC_Board board = player.m_FC_ClientBoard;
		if (GetGame().IsDedicatedServer())
			return player.m_FC_ServerAim && player.m_FC_ServerBoard && Square(player.m_FC_ServerBoard, target) >= 0;
		if (!board && target) board = FC_Board.Cast(target.GetObject());
		return board && board.CanAimAtBoard(player) && Square(board, target) >= 0;
	}

	override void OnStartServer(ActionData action_data)
	{
		PlayerBase player = action_data.m_Player;
		FC_Board board = player.m_FC_ServerBoard;
		if (player.m_FC_ServerAim && board)
		{
			int sq = Square(board, action_data.m_Target);
			if (sq >= 0) board.HandleClick(player, sq, 5);
		}
	}

	int Square(FC_Board board, ActionTarget target)
	{
		if (!target || !target.GetObject() || (!target.GetObject().IsInherited(FC_Piece) && target.GetObject() != board)) return -1;
		vector hit = board.WorldToModel(target.GetCursorHitPos());
		if (hit[0] < -0.2 || hit[0] >= 0.2 || hit[2] < -0.2 || hit[2] >= 0.2 || Math.AbsFloat(hit[1]) > 0.15) return -1;
		int row = Math.Floor((hit[2] + 0.2) / 0.05);
		int col = Math.Floor((hit[0] + 0.2) / 0.05);
		return row * 8 + col;
	}
}

class FC_ActionAimLeave extends FC_ActionAimCell
{
	void FC_ActionAimLeave() { m_Text = "Закончить игру прицелом"; }

	override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
	{
		if (GetGame().IsDedicatedServer())
			return player.m_FC_ServerAim && player.m_FC_ServerBoard == target.GetObject();
		FC_Board board = FC_Board.Cast(target.GetObject());
		return board && board.CanAimAtBoard(player);
	}

	override void OnStartServer(ActionData action_data)
	{
		PlayerBase player = action_data.m_Player;
		if (player.m_FC_ServerAim && player.m_FC_ServerBoard) player.m_FC_ServerBoard.Release(player);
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

modded class ActionConstructor
{
	override void RegisterActions(TTypenameArray actions)
	{
		super.RegisterActions(actions);
		actions.Insert(FC_ActionDeploy);
		actions.Insert(FC_ActionSit);
		actions.Insert(FC_ActionSolo);
		actions.Insert(FC_ActionAimSolo);
		actions.Insert(FC_ActionAimCell);
		actions.Insert(FC_ActionAimLeave);
		actions.Insert(FC_ActionFold);
	}
}
