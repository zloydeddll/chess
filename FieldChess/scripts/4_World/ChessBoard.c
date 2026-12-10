class FC_Kit extends ItemBase
{
	override bool IsDeployable() { return true; }
	override bool IsBasebuildingKit() { return true; }

	override void SetActions()
	{
		super.SetActions();
		AddAction(ActionTogglePlaceObject);
		AddAction(ActionDeployObject);
	}

	override void OnPlacementComplete(Man player, vector position = "0 0 0", vector orientation = "0 0 0")
	{
		super.OnPlacementComplete(player, position, orientation);
		if (!GetGame().IsServer()) return;
		FC_Board board = FC_Board.Cast(GetGame().CreateObjectEx("FC_Board", position, ECE_NONE));
		if (board)
		{
			board.SetPosition(position);
			board.SetOrientation(orientation);
			board.RefreshPieces();
		}
	}
}

modded class Hologram
{
	override void EvaluateCollision(ItemBase action_item = null)
	{
		super.EvaluateCollision(action_item);
		Object projection = GetProjectionEntity();
		if (!projection || projection.GetType() != "FC_Projection" || IsColliding()) return;

		for (int i = 0; i < 4; i++)
		{
			int column = i % 2;
			int row = i / 2;
			vector cornerOffset = Vector(-0.212 + column * 0.424, 0, -0.212 + row * 0.424);
			vector corner = projection.ModelToWorld(cornerOffset);
			vector contact, normal;
			int component;
			bool supported = DayZPhysics.RaycastRV(corner + "0 0.04 0", corner - "0 0.045 0", contact, normal, component, null, null, projection, false, false, ObjIntersectGeom);
			if (!supported || normal[1] < 0.98 || Math.AbsFloat(corner[1] - contact[1]) > 0.018)
			{
				SetIsColliding(true);
				return;
			}
		}
	}
}

class FC_Piece extends ItemBase
{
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
}

class FC_Board extends ItemBase
{
	static const int ENTER = 4741021;
	static const int LEAVE = 4741022;
	static const int CLICK = 4741023;
	static const int SELECT = 4741024;
	static const int NOTICE = 4741025;

	protected int m_Occupied;
	protected ref FC_Rules m_Rules;
	protected ref array<FC_Piece> m_Pieces = new array<FC_Piece>;
	protected ref array<int> m_Displayed = new array<int>;
	protected PlayerBase m_White;
	protected PlayerBase m_Black;
	protected bool m_Finished;
	protected int m_Selected = -1;

	void FC_Board()
	{
		RegisterNetSyncVariableInt("m_Occupied", 0, 3);
		m_Pieces.Resize(64);
		m_Displayed.Resize(64);
	}

	override void EEInit()
	{
		super.EEInit();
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
			m_Pieces[sq] = piece;
		}
	}

	int Approach(PlayerBase player)
	{
		vector pos = WorldToModel(player.GetPosition());
		if (Math.AbsFloat(pos[0]) > 0.62 || Math.AbsFloat(pos[1]) > 1.65 || Math.AbsFloat(pos[2]) > 1.4) return 0;
		if (pos[2] < -0.26) return 1;
		if (pos[2] > 0.26) return -1;
		return 0;
	}

	bool CanSit(PlayerBase player)
	{
		if (!player || player.GetItemInHands() || player.IsUnconscious()) return false;
		int side = Approach(player);
		if (side == 1) return (m_Occupied & 1) == 0;
		if (side == -1) return (m_Occupied & 2) == 0;
		return false;
	}

	bool CanFold() { return m_Occupied == 0; }

	void Fold()
	{
		CheckSeats();
		if (!CanFold()) return;
		if (GetGame().CreateObjectEx("FC_Kit", ModelToWorld("0 0.025 0"), ECE_CREATEPHYSICS))
			GetGame().ObjectDelete(this);
	}

	void Send(PlayerBase player, int message, int value)
	{
		if (player && (player.GetIdentity() || !GetGame().IsMultiplayer()))
			GetGame().RPCSingleParam(this, message, new Param1<int>(value), true, player.GetIdentity());
	}

	void Sit(PlayerBase player)
	{
		CheckSeats();
		if (!CanSit(player) || player.m_FC_ServerBoard) return;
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
		if (m_White && m_Black)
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
			Send(player, LEAVE, 0);
		}
		if (m_White == player) m_White = null;
		if (m_Black == player) m_Black = null;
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
		if (!m_White || !m_Black || m_Finished || sq < 0 || sq >= 64) return;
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
			if (m_White && sender == m_White.GetIdentity()) player = m_White;
			else if (m_Black && sender == m_Black.GetIdentity()) player = m_Black;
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
		if (rpc_type == ENTER)
		{
			player.m_FC_ClientBoard = this;
			player.m_FC_ClientSide = value.param1;
			player.m_FC_ClientSelection = -1;
			player.GetEmoteManager().CreateEmoteCBFromMenu(EmoteConstants.ID_EMOTE_SITA);
		}
		else if (player.m_FC_ClientBoard == this)
		{
			switch (rpc_type)
			{
				case LEAVE: player.m_FC_ClientBoard = null; break;
				case SELECT: player.m_FC_ClientSelection = value.param1; break;
				case NOTICE:
					switch (value.param1)
					{
						case 1: player.MessageStatus("White moves first. Right click to leave."); break;
						case 2: player.MessageStatus("Check."); break;
						case 3: player.MessageStatus("Draw."); break;
						case 4: player.MessageStatus("Checkmate."); break;
					}
					break;
			}
		}
	}

	override void SetActions()
	{
		super.SetActions();
		AddAction(FC_ActionSit);
		AddAction(FC_ActionFold);
	}
}

class FC_ActionSit extends ActionInteractBase
{
	void FC_ActionSit()
	{
		m_Text = "����� �� �嬠��";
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

class FC_ActionFold extends FC_ActionSit
{
	void FC_ActionFold() { m_Text = "������� �嬠��"; }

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
		actions.Insert(FC_ActionSit);
		actions.Insert(FC_ActionFold);
	}
}
