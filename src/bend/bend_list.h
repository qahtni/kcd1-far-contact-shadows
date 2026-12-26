// Port of BuildDispatchList from bend_sss_cpu.h (Copyright 2023 Sony Interactive Entertainment, Apache License 2.0; MODIFIED: plain integers, one quadrant per call,
// removed lists become group counts of 0). Used by bend_setup.hlsl and, for the check against the original, by test_list.cpp.
// q = quadrant 0-3, b0-b3 = screen bounds relative to the light. A and B = the two dispatches: groups y, groups z, wave offset x, y (before scaling by the wave size)
void BendQuad(int q, int b0, int b1, int b2, int b3, OUTINT ay, OUTINT az, OUTINT ax0, OUTINT ax1, OUTINT by, OUTINT bz, OUTINT bx0, OUTINT bx1)
{
	int W = 64;
	bool vertical = (q == 0) || (q == 3);
	bool right = (q == 1) || (q == 3), top = (q == 2) || (q == 3);
	int c0 = MAXI(0, right ? b0 : -b2) / W;
	int c1 = MAXI(0, top ? b1 : -b3) / W;
	int c2 = MAXI(0, (right ? b2 : -b0) + W * (vertical ? 1 : 2) - 1) / W;
	int c3 = MAXI(0, (top ? b3 : -b1) + W * (vertical ? 2 : 1) - 1) / W;
	ay = 0; az = 0; ax0 = 0; ax1 = 0; by = 0; bz = 0; bx0 = 0; bx1 = 0;
	if ((c2 - c0) > 0 && (c3 - c1) > 0)
	{
		ay = c2 - c0; az = c3 - c1;
		ax0 = (right ? c0 : -c2) + (top ? 1 : 0);
		ax1 = (top ? -c3 : c1) + (right ? 1 : 0);
		int d = b0 - b1;
		if (q == 1) d = b2 + b1;
		if (q == 2) d = -b0 - b3;
		if (q == 3) d = -b2 + b3;
		d = (d + W - 1) / W;
		if (d > 0)
		{
			by = ay; bz = az; bx0 = ax0; bx1 = ax1;
			if (q == 0) { bz = MINI(az, d); az -= bz; bx1 = ax1 + az; bx0 -= 1; by += 1; }
			if (q == 1) { by = MINI(ay, d); ay -= by; bx0 = ax0 + ay; bz += 1; }
			if (q == 2) { by = MINI(ay, d); ay -= by; ax0 += by; bz += 1; bx1 -= 1; }
			if (q == 3) { bz = MINI(az, d); az -= bz; ax1 += bz; by += 1; }
			if (by <= 0 || bz <= 0) { by = 0; bz = 0; }
			if (ay <= 0 || az <= 0) { ay = 0; az = 0; }
		}
	}
}
