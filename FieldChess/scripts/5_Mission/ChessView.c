modded class MissionGameplay
{
	protected FC_Board m_FC_ViewBoard;
	protected Camera m_FC_Camera;
	protected Object m_FC_Marker;
	protected int m_FC_Marked = -1;
	protected bool m_FC_LeftWasDown;
	protected bool m_FC_RightWasDown;
	protected bool m_FC_KeyWasDown;
	protected int m_FC_KeyboardSquare = -1;

	override void OnUpdate(float timeslice)
	{
		super.OnUpdate(timeslice);
		PlayerBase player = PlayerBase.Cast(GetGame().GetPlayer());
		FC_Board board;
		if (player) board = player.m_FC_ClientBoard;
		if (!board && m_FC_Marker) FC_StopView();

		if (m_FC_Camera && (!board || board != m_FC_ViewBoard || !player.IsAlive() || player.IsUnconscious() || GetGame().GetUIManager().GetMenu()))
		{
			if (board) FC_Leave(player);
			else FC_StopView();
			return;
		}
		if (!board) return;
		if (player.m_FC_ClientAim)
		{
			FC_Mark(board, player.m_FC_ClientSelection);
			return;
		}
		if (!m_FC_Camera && !FC_StartView(board, player.m_FC_ClientSide))
		{
			FC_Leave(player);
			return;
		}

		bool left = (GetMouseState(MouseState.LEFT) & 0x80000000) != 0;
		bool right = (GetMouseState(MouseState.RIGHT) & 0x80000000) != 0;
		if ((right && !m_FC_RightWasDown) || KeyState(KeyCode.KC_ESCAPE))
		{
			FC_Leave(player);
			return;
		}
		if (left && !m_FC_LeftWasDown)
			FC_MouseMove(board);
		m_FC_LeftWasDown = left;
		m_FC_RightWasDown = right;
		FC_Keyboard(player, board);
		int mark = player.m_FC_ClientSelection;
		if (m_FC_KeyboardSquare >= 0)
			mark = m_FC_KeyboardSquare;
		FC_Mark(board, mark);
	}

	override void OnMouseButtonPress(int button)
	{
		if (!m_FC_Camera || !m_FC_ViewBoard)
		{
			super.OnMouseButtonPress(button);
			return;
		}
		PlayerBase player = PlayerBase.Cast(GetGame().GetPlayer());
		if (!player || player.m_FC_ClientBoard != m_FC_ViewBoard) return;
		if (button == MouseState.RIGHT)
		{
			m_FC_RightWasDown = true;
			FC_Leave(player);
		}
		else if (button == MouseState.LEFT && !m_FC_LeftWasDown)
		{
			m_FC_LeftWasDown = true;
			FC_MouseMove(m_FC_ViewBoard);
		}
	}

	void FC_MouseMove(FC_Board board)
	{
		m_FC_KeyboardSquare = -1;
		int sq = FC_PointerSquare(board);
		if (sq >= 0) FC_Submit(board, sq);
	}

	void FC_Submit(FC_Board board, int sq)
	{
		int promotion = 5;
		if (KeyState(KeyCode.KC_N)) promotion = 2;
		else if (KeyState(KeyCode.KC_B)) promotion = 3;
		else if (KeyState(KeyCode.KC_R)) promotion = 4;
		if (GetGame().IsMultiplayer())
			GetGame().RPCSingleParam(board, FC_Board.CLICK, new Param2<int, int>(sq, promotion), true);
		else
			board.HandleClick(PlayerBase.Cast(GetGame().GetPlayer()), sq, promotion);
	}

	void FC_Keyboard(PlayerBase player, FC_Board board)
	{
		int dx = 0;
		int dy = 0;
		if (KeyState(KeyCode.KC_LEFT)) dx = -1;
		else if (KeyState(KeyCode.KC_RIGHT)) dx = 1;
		else if (KeyState(KeyCode.KC_UP)) dy = 1;
		else if (KeyState(KeyCode.KC_DOWN)) dy = -1;
		bool enter = KeyState(KeyCode.KC_RETURN) != 0;
		bool key = enter || dx != 0 || dy != 0;
		if (key && !m_FC_KeyWasDown)
		{
			if (m_FC_KeyboardSquare < 0)
			{
				m_FC_KeyboardSquare = 12;
				if (player.m_FC_ClientSide < 0) m_FC_KeyboardSquare = 52;
			}
			else if (enter)
				FC_Submit(board, m_FC_KeyboardSquare);
			else
			{
				int col = m_FC_KeyboardSquare % 8;
				int row = m_FC_KeyboardSquare / 8;
				col = Math.Clamp(col + dx * player.m_FC_ClientSide, 0, 7);
				row = Math.Clamp(row + dy * player.m_FC_ClientSide, 0, 7);
				m_FC_KeyboardSquare = row * 8 + col;
			}
		}
		m_FC_KeyWasDown = key;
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
		GetGame().GetInput().ChangeGameFocus(1, INPUT_DEVICE_MOUSE);
		GetGame().GetUIManager().ShowUICursor(true);
		m_FC_LeftWasDown = (GetMouseState(MouseState.LEFT) & 0x80000000) != 0;
		m_FC_RightWasDown = (GetMouseState(MouseState.RIGHT) & 0x80000000) != 0;
		m_FC_KeyWasDown = false;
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
		m_FC_KeyboardSquare = -1;
		m_FC_ViewBoard = null;
		if (!m_FC_Camera) return;
		PlayerBase player = PlayerBase.Cast(GetGame().GetPlayer());
		if (player && player.GetEmoteManager().GetGesture() == EmoteConstants.ID_EMOTE_SITA)
			player.GetEmoteManager().m_InstantCancelEmote = true;
		m_FC_Camera.SetActive(false);
		GetGame().ObjectDelete(m_FC_Camera);
		m_FC_Camera = null;
		GetGame().GetInput().ChangeGameFocus(-1, INPUT_DEVICE_MOUSE);
		GetGame().GetUIManager().ShowUICursor(false);
	}

	int FC_PointerSquare(FC_Board board)
	{
		int mouseX, mouseY;
		GetMousePos(mouseX, mouseY);
		for (int row = 0; row < 8; row++)
		{
			for (int col = 0; col < 8; col++)
			{
				float x = -0.2 + col * 0.05;
				float z = -0.2 + row * 0.05;
				vector a = GetGame().GetScreenPos(board.ModelToWorld(Vector(x, 0.036, z)));
				vector b = GetGame().GetScreenPos(board.ModelToWorld(Vector(x + 0.05, 0.036, z)));
				vector c = GetGame().GetScreenPos(board.ModelToWorld(Vector(x + 0.05, 0.036, z + 0.05)));
				vector d = GetGame().GetScreenPos(board.ModelToWorld(Vector(x, 0.036, z + 0.05)));
				float ab = FC_Edge(a, b, mouseX, mouseY);
				float bc = FC_Edge(b, c, mouseX, mouseY);
				float cd = FC_Edge(c, d, mouseX, mouseY);
				float da = FC_Edge(d, a, mouseX, mouseY);
				if ((ab > 0 && bc >= 0 && cd >= 0 && da >= 0) || (ab < 0 && bc <= 0 && cd <= 0 && da <= 0))
					return row * 8 + col;
			}
		}
		return -1;
	}

	float FC_Edge(vector a, vector b, int x, int y)
	{
		return (b[0] - a[0]) * (y - a[1]) - (b[1] - a[1]) * (x - a[0]);
	}

	void FC_Mark(FC_Board board, int sq)
	{
		if (sq == m_FC_Marked && (sq < 0 || m_FC_Marker)) return;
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
