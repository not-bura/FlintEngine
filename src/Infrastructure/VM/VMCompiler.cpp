#include "VMCompiler.h"
#include "Domain/UTF8/UTF8.h"

using namespace FlintEngine;

void VMCompiler::Compile()
{
	auto source = "source code";
	auto j = u8"kkkkk";

	UTF8StringView a = { u8"AA" };

	UTF8StringView text = { source };
	UTF8StringView text2 = { j };

	auto tes = text[0];
}
