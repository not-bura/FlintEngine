#pragma once

using si1 = signed char;
using si2 = short;
using si4 = int;
using si8 = long long;

using ui1 = unsigned char;
using ui2 = unsigned short;
using ui4 = unsigned int;
using ui8 = unsigned long long;

using sf4 = float;
using sf8 = double;

using size =
#ifdef _WIN64
	unsigned long long
#else
	unsigned int
#endif
	;

using intptr =
#ifdef _WIN64
	long long
#else
	int
#endif
	;
