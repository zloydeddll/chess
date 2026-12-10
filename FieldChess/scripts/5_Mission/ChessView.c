modded class MissionGameplay
{
	protected FC_Board m_FC_ViewBoard;
	protected Camera m_FC_Camera;
	protected Object m_FC_Marker;
	protected int m_FC_Marked = -1;
	protected bool m_FC_LeftWasDown;
	protected bool m_FC_RightWasDown;

	override void OnUpdate(float timeslice)
	{
		super.OnUpdate(timeslice);
		PlayerBase player = PlayerBase.Cast(GetGame().GetPlayer());
		FC_Board board;
		if (player) board = player.m_FC_ClientBoard;

		if (m_FC_Camera && (!board || board != m_FC_ViewBoard || !player.IsAlive() || player.IsUnconscious() || GetGame().GetUIManager().GetMenu()))
		{
			if (board) FC_Leave(player);
			else FC_StopView();
			return;
		}
		if (!board) return;
		if (!m_FC_Camera && !FC_StartView(board, player.m_FC_ClientSide))
		{
			FC_Leave(player);
			return;
		}

		bool left = (GetMouseState(MouseState.LEFT) & 0x80000000) != 0;
		bool right = (GetMouseState(MouseState.RIGHT) & 0x80000000) != 0;
		if (right && !m_FC_RightWasDown)
		{
			FC_Leave(player);
			return;
		}
		if (left && !m_FC_LeftWasDown)
		{
			int sq = FC_PointerSquare(board);
			if (sq >= 0)
			{
				int promotion = 5;
				if (KeyState(KeyCode.KC_N)) promotion = 2;
				else if (KeyState(KeyCode.KC_B)) promotion = 3;
				else if (KeyState(KeyCode.KC_R)) promotion = 4;
				if (GetGame().IsMultiplayer())
					GetGame().RPCSingleParam(board, FC_Board.CLICK, new Param2<int, int>(sq, promotion), true);
				else
					board.HandleClick(player, sq, promotion);
			}
		}
		m_FC_LeftWasDown = left;
		m_FC_RightWasDown = right;
		FC_Mark(board, player.m_FC_ClientSelection);
	}

	bool FC_StartView(FC_Board board, int side)
	{
		vector loc = board.ModelToWorld(Vector(0, 0.59, -0.33 * side));
		m_FC_Camera = Camera.Cast(GetGame().CreateObject("staticcamera", loc, true));
		if (!m_FC_Camera) return false;
		m_FC_ViewBoard = board;
		m_FC_Camera.LookAt(board.ModelToWorld("0 0.034 0"));
		m_FC_Camera.SetFOV(0.90);
		m_FC_Camera.SetActive(true);
		GetGame().GetInput().ChangeGameFocus(1);
		GetGame().GetUIManager().ShowUICursor(true);
		m_FC_LeftWasDown = true;
		m_FC_RightWasDown = true;
		return true;
	}

	void FC_Leave(PlayerBase player)
	{
		FC_Board board = player.m_FC_ClientBoard;
		player.m_FC_ClientBoard = null;
		player.m_FC_ClientSelection = -1;
		if (board)
		{
			if (GetGame().IsMultiplayer())
				GetGame().RPCSingleParam(board, FC_Board.LEAVE, new Param1<int>(0), true);
			else
				board.Release(player);
		}
		FC_StopView();
	}

	void FC_StopView()
	{
		if (m_FC_Marker) GetGame().ObjectDelete(m_FC_Marker);
		m_FC_Marker = null;
		m_FC_Marked = -1;
		m_FC_ViewBoard = null;
		if (!m_FC_Camera) return;
		PlayerBase player = PlayerBase.Cast(GetGame().GetPlayer());
		if (player && player.GetEmoteManager().GetGesture() == EmoteConstants.ID_EMOTE_SITA)
			player.GetEmoteManager().m_InstantCancelEmote = true;
		m_FC_Camera.SetActive(false);
		GetGame().ObjectDelete(m_FC_Camera);
		m_FC_Camera = null;
		GetGame().GetInput().ChangeGameFocus(-1);
		GetGame().GetUIManager().ShowUICursor(false);
	}

	int FC_PointerSquare(FC_Board board)
	{
		vector origin = GetGame().GetCurrentCameraPosition();
		vector dir = GetGame().GetPointerDirection();
		vector from = board.WorldToModel(origin);
		vector to = board.WorldToModel(origin + dir);
		vector localDir = to - from;
		if (localDir[1] >= -0.0001) return -1;
		float t = (0.036 - from[1]) / localDir[1];
		if (t <= 0) return -1;
		vector hit = from + localDir * t;
		if (hit[0] < -0.2 || hit[0] >= 0.2 || hit[2] < -0.2 || hit[2] >= 0.2) return -1;
		return Math.Floor((hit[2] + 0.2) / 0.05) * 8 + Math.Floor((hit[0] + 0.2) / 0.05);
	}

	void FC_Mark(FC_Board board, int sq)
	{
		if (sq == m_FC_Marked) return;
		m_FC_Marked = sq;
		if (m_FC_Marker) GetGame().ObjectDelete(m_FC_Marker);
		m_FC_Marker = null;
		if (sq < 0) return;
		m_FC_Marker = GetGame().CreateObjectEx("FC_Marker", board.CellCenter(sq), ECE_LOCAL);
		if (m_FC_Marker) m_FC_Marker.SetOrientation(board.GetOrientation());
	}

	override void OnMissionFinish()
	{
		FC_StopView();
		super.OnMissionFinish();
	}
}
