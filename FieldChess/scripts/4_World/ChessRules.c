// Squares are rank * 8 + file. Positive pieces are white.
class FC_Rules
{
	ref array<int> cells = {4,2,3,5,6,3,2,4,1,1,1,1,1,1,1,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,-1,-1,-1,-1,-1,-1,-1,-1,-4,-2,-3,-5,-6,-3,-2,-4};
	int turn = 1;
	int ep = -1;
	int rights = 15;
	int quiet;

	int Sign(int n)
	{
		if (n < 0) return -1;
		return 1;
	}

	int File(int square)
	{
		return square % 8;
	}

	int Rank(int square)
	{
		return (square - File(square)) / 8;
	}

	bool Pattern(int a, int b, bool attack)
	{
		int p = cells[a];
		int originFile = File(a);
		int originRank = Rank(a);
		int dx = File(b) - originFile;
		int dy = Rank(b) - originRank;
		int x = Math.AbsInt(dx);
		int y = Math.AbsInt(dy);
		int side = Sign(p);
		int kind = Math.AbsInt(p);

		if (kind == 1)
		{
			if (x == 1 && dy == side)
				return attack || cells[b] != 0 || (b == ep && cells[b - 8 * side] == -side);
			if (attack || x != 0 || cells[b] != 0) return false;
			if (dy == side) return true;
			return dy == 2 * side && ((side == 1 && originRank == 1) || (side == -1 && originRank == 6)) && cells[a + 8 * side] == 0;
		}
		if (kind == 2) return (x == 1 && y == 2) || (x == 2 && y == 1);
		if (kind == 6) return x <= 1 && y <= 1;

		bool diagonal = x == y;
		bool straight = x == 0 || y == 0;
		if (kind == 3 && !diagonal) return false;
		if (kind == 4 && !straight) return false;
		if (kind == 5 && !diagonal && !straight) return false;
		if (kind < 3 || kind > 5) return false;

		int fileStep = 0;
		int rankStep = 0;
		if (dx != 0) fileStep = Sign(dx);
		if (dy != 0) rankStep = Sign(dy);
		int distance = x;
		if (y > distance) distance = y;
		for (int leg = 1; leg < distance; leg++)
		{
			int file = originFile + leg * fileStep;
			int rank = originRank + leg * rankStep;
			if (cells[rank * 8 + file] != 0) return false;
		}
		return true;
	}

	bool Attacked(int sq, int enemy)
	{
		for (int i = 0; i < 64; i++)
			if (i != sq && cells[i] * enemy > 0 && Pattern(i, sq, true)) return true;
		return false;
	}

	bool InCheck(int side)
	{
		int king = cells.Find(6 * side);
		return king >= 0 && Attacked(king, -side);
	}

	int CastleBit(int rook)
	{
		switch (rook)
		{
			case 0: return 1;
			case 7: return 2;
			case 56: return 4;
			case 63: return 8;
		}
		return 0;
	}

	bool Move(int a, int b, int promotion, bool commit)
	{
		if (a < 0 || a >= 64 || b < 0 || b >= 64 || a == b) return false;
		int p = cells[a];
		int target = cells[b];
		if (p * turn <= 0 || target * turn > 0 || Math.AbsInt(target) == 6) return false;

		int rook = -1;
		int rookTo = -1;
		if (p == 6 * turn && Math.AbsInt(b - a) == 2 && (a == 4 || a == 60))
		{
			int d = Sign(b - a);
			rook = a + 3;
			if (d < 0) rook = a - 4;
			rookTo = a + d;
			if ((rights & CastleBit(rook)) == 0 || cells[rook] != 4 * turn || target || cells[rookTo] || (d < 0 && cells[a - 3]) || InCheck(turn)) return false;
			cells[a] = 0;
			bool crossing = Attacked(rookTo, -turn);
			cells[a] = p;
			if (crossing) return false;
			cells[rook] = 0;
			cells[rookTo] = 4 * turn;
		}
		else if (!Pattern(a, b, false)) return false;

		int taken = -1;
		bool pawn = Math.AbsInt(p) == 1;
		if (pawn && b == ep && target == 0 && File(a) != File(b))
		{
			taken = b - turn * 8;
			cells[taken] = 0;
		}

		cells[a] = 0;
		cells[b] = p;
		if (pawn && (b < 8 || b >= 56))
		{
			if (promotion < 2 || promotion > 5) promotion = 5;
			cells[b] = promotion * turn;
		}

		bool valid = !InCheck(turn);
		if (!valid || !commit)
		{
			cells[a] = p;
			cells[b] = target;
			if (taken >= 0) cells[taken] = -turn;
			if (rook >= 0)
			{
				cells[rook] = 4 * turn;
				cells[rookTo] = 0;
			}
			return valid;
		}

		rights = rights & ~CastleBit(a) & ~CastleBit(b);
		if (p == 6) rights = rights & 12;
		if (p == -6) rights = rights & 3;
		ep = -1;
		if (pawn && Math.AbsInt(b - a) == 16) ep = (b + a) / 2;
		quiet++;
		if (pawn || target || taken >= 0) quiet = 0;
		turn = -turn;
		return true;
	}

	bool HasMove()
	{
		for (int a = 0; a < 64; a++)
		{
			if (cells[a] * turn <= 0) continue;
			for (int b = 0; b < 64; b++)
				if (Move(a, b, 5, false)) return true;
		}
		return false;
	}
}
