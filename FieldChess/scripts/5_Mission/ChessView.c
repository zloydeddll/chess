modded class MissionGameplay
{
	protected FC_Board m_FC_ViewBoard;
	protected bool m_FC_ViewActive;
	protected HumanInputController m_FC_InputController;
	protected ref array<string> m_FC_InputExcludes = new array<string>;
	protected float m_FC_LastClickTime;
	protected Object m_FC_Marker;
	protected ref array<Object> m_FC_LegalMarkers = new array<Object>;
	protected int m_FC_MarkedLow;
	protected int m_FC_MarkedHigh;
	protected int m_FC_Marked = -1;
	protected bool m_FC_LeftWasDown;
	protected bool m_FC_RightWasDown;
	protected bool m_FC_LeaveRequested;
	protected bool m_FC_BlockPauseUntilRelease;
	protected bool m_FC_KeyWasDown;
	protected int m_FC_KeyboardSquare = -1;

	override void OnUpdate(float timeslice)
	{
		PlayerBase player = PlayerBase.Cast(GetGame().GetPlayer());
		bool escape = KeyState(KeyCode.KC_ESCAPE) != 0;
		if (m_FC_ViewActive && (m_FC_LeaveRequested || escape))
		{
			if (escape) m_FC_BlockPauseUntilRelease = true;
			m_PauseQueued = false;
			if (player) FC_Leave(player);
			else FC_StopView();
		}
		if (!m_FC_ViewActive && player && player.m_FC_ClientBoard && player.IsAlive() && !player.IsUnconscious() && !GetGame().GetUIManager().GetMenu())
			FC_StartView(player, player.m_FC_ClientBoard);

		super.OnUpdate(timeslice);
		if (m_FC_BlockPauseUntilRelease && !escape && !GetUApi().GetInputByID(UAUIMenu).LocalPress())
			m_FC_BlockPauseUntilRelease = false;
		player = PlayerBase.Cast(GetGame().GetPlayer());
		FC_Board board;
		if (player) board = player.m_FC_ClientBoard;
		if (m_FC_ViewActive && (!board || board != m_FC_ViewBoard || !player.IsAlive() || player.IsUnconscious() || GetGame().GetUIManager().GetMenu()))
		{
			if (board) FC_Leave(player);
			else FC_StopView();
			return;
		}
		if (!board) return;
		if (!m_FC_ViewActive)
		{
			if (!player.IsAlive() || player.IsUnconscious() || GetGame().GetUIManager().GetMenu())
			{
				FC_Leave(player);
				return;
			}
			FC_StartView(player, board);
		}

		bool left = (GetMouseState(MouseState.LEFT) & 0x80000000) != 0;
		bool right = (GetMouseState(MouseState.RIGHT) & 0x80000000) != 0;
		if (right && !m_FC_RightWasDown)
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
		FC_ShowLegal(board, player.m_FC_LegalLow, player.m_FC_LegalHigh);
	}

	override void Pause()
	{
		if (m_FC_ViewActive || m_FC_BlockPauseUntilRelease)
		{
			m_PauseQueued = false;
			m_FC_BlockPauseUntilRelease = true;
			if (m_FC_ViewActive) m_FC_LeaveRequested = true;
			return;
		}
		super.Pause();
	}

	override void OnMouseButtonPress(int button)
	{
		if (!m_FC_ViewActive || !m_FC_ViewBoard)
		{
			super.OnMouseButtonPress(button);
			return;
		}
		PlayerBase player = PlayerBase.Cast(GetGame().GetPlayer());
		if (!player || player.m_FC_ClientBoard != m_FC_ViewBoard) return;
		if (button == MouseState.RIGHT)
		{
			m_FC_RightWasDown = true;
			m_FC_LeaveRequested = true;
		}
		else if (button == MouseState.LEFT && !m_FC_LeftWasDown)
		{
			m_FC_LeftWasDown = true;
			FC_MouseMove(m_FC_ViewBoard);
		}
	}

	void FC_MouseMove(FC_Board board)
	{
		float now = GetGame().GetTickTime();
		if (now - m_FC_LastClickTime < 0.075) return;
		m_FC_LastClickTime = now;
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
				int row = (m_FC_KeyboardSquare - col) / 8;
				col = Math.Clamp(col + dx * player.m_FC_ClientSide, 0, 7);
				row = Math.Clamp(row + dy * player.m_FC_ClientSide, 0, 7);
				m_FC_KeyboardSquare = row * 8 + col;
			}
		}
		m_FC_KeyWasDown = key;
	}

	void FC_StartView(PlayerBase player, FC_Board board)
	{
		m_FC_ViewBoard = board;
		m_FC_ViewActive = true;
		m_FC_LeaveRequested = false;
		m_PauseQueued = false;
		GetGame().GetInput().ChangeGameFocus(1, INPUT_DEVICE_MOUSE);
		GetGame().GetInput().ChangeGameFocus(1, INPUT_DEVICE_MOUSE_AXIS);
		array<string> excludes = {"movement", "stances", "actions", "aiming", "optics"};
		foreach (string exclude : excludes)
			if (!IsInputExcludeActive(exclude))
				m_FC_InputExcludes.Insert(exclude);
		AddActiveInputExcludes(m_FC_InputExcludes);
		m_FC_InputController = player.GetInputController();
		if (m_FC_InputController)
		{
			m_FC_InputController.ResetFreeLookToggle();
			FC_OverrideInput(HumanInputControllerOverrideType.ENABLED);
		}
		m_FC_LastClickTime = -1;
		GetGame().GetUIManager().ShowUICursor(true);
		m_FC_LeftWasDown = (GetMouseState(MouseState.LEFT) & 0x80000000) != 0;
		m_FC_RightWasDown = (GetMouseState(MouseState.RIGHT) & 0x80000000) != 0;
		m_FC_KeyWasDown = false;
	}

	void FC_OverrideInput(HumanInputControllerOverrideType mode)
	{
		m_FC_InputController.OverrideMovementSpeed(mode, 0);
		m_FC_InputController.OverrideFreeLook(mode, false);
		m_FC_InputController.OverrideAimChangeX(mode, 0);
		m_FC_InputController.OverrideAimChangeY(mode, 0);
	}

	void FC_Leave(PlayerBase player)
	{
		FC_Board board = player.m_FC_ClientBoard;
		player.m_FC_ClientBoard = null;
		player.m_FC_ClientSelection = -1;
		FC_StopView();
		if (board)
		{
			if (GetGame().IsMultiplayer())
				GetGame().RPCSingleParam(board, FC_Board.LEAVE, new Param1<int>(0), true);
			else
				board.Release(player);
		}
	}

	void FC_StopView()
	{
		if (m_FC_ViewActive)
		{
			m_FC_ViewActive = false;
			if (m_FC_InputController)
			{
				FC_OverrideInput(HumanInputControllerOverrideType.DISABLED);
				m_FC_InputController = null;
			}
			RemoveActiveInputExcludes(m_FC_InputExcludes);
			m_FC_InputExcludes.Clear();
			GetGame().GetInput().ChangeGameFocus(-1, INPUT_DEVICE_MOUSE_AXIS);
			GetGame().GetInput().ChangeGameFocus(-1, INPUT_DEVICE_MOUSE);
			if (!GetGame().GetUIManager().GetMenu())
				GetGame().GetUIManager().ShowUICursor(false);
		}
		if (m_FC_Marker) GetGame().ObjectDelete(m_FC_Marker);
		m_FC_Marker = null;
		FC_ClearLegal();
		m_FC_Marked = -1;
		m_FC_KeyboardSquare = -1;
		m_FC_ViewBoard = null;
		m_FC_LeaveRequested = false;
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
				vector a = GetGame().GetScreenPos(board.CellPoint(x, z));
				vector b = GetGame().GetScreenPos(board.CellPoint(x + 0.05, z));
				vector c = GetGame().GetScreenPos(board.CellPoint(x + 0.05, z + 0.05));
				vector d = GetGame().GetScreenPos(board.CellPoint(x, z + 0.05));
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
		m_FC_Marker = GetGame().CreateObjectEx("FC_Marker", board.CellCenter(sq), ECE_LOCAL | ECE_KEEPHEIGHT);
		if (m_FC_Marker) m_FC_Marker.SetOrientation(board.GetOrientation());
	}

	void FC_ShowLegal(FC_Board board, int low, int high)
	{
		if (m_FC_MarkedLow == low && m_FC_MarkedHigh == high) return;
		FC_ClearLegal();
		m_FC_MarkedLow = low;
		m_FC_MarkedHigh = high;
		for (int square = 0; square < 64; square++)
		{
			int bits = low;
			int bit = square;
			if (square >= 32)
			{
				bits = high;
				bit -= 32;
			}
			if ((bits & (1 << bit)) == 0) continue;
			Object marker = GetGame().CreateObjectEx("FC_LegalMarker", board.CellCenter(square), ECE_LOCAL | ECE_KEEPHEIGHT);
			if (marker)
			{
				marker.SetOrientation(board.GetOrientation());
				m_FC_LegalMarkers.Insert(marker);
			}
		}
	}

	void FC_ClearLegal()
	{
		foreach (Object marker : m_FC_LegalMarkers)
			if (marker) GetGame().ObjectDelete(marker);
		m_FC_LegalMarkers.Clear();
		m_FC_MarkedLow = 0;
		m_FC_MarkedHigh = 0;
	}

	override void OnMissionFinish()
	{
		FC_StopView();
		super.OnMissionFinish();
	}
}
