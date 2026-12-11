// fceuxs5 frontend: the Cheats screen (pause menu > Cheats), over the paused game.
//
// The list is the running game's cheats (fe_cheats.h: libretro-database's collection, found by the game's No-Intro
// name, plus the player's own). Cross switches one on / off at once, Triangle switches them all off, Square deletes
// a code the player typed in, the first row adds one (Game Genie, Pro Action Replay or "AAAA:VV").
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "fe_menu.h"

#include "fe_cheats.h"
#include "fe_emu.h"
#include "fe_i18n.h"
#include "fe_osk.h"
#include "fe_text.h"
#include "fe_ui.h"

#include "ProsperoVideo.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <cstdio>
#include <functional>
#include <vector>

namespace fe
{
namespace
{
std::string Upper(std::string s)
{
	std::string out;
	for (char c : s)
		if (!isspace(static_cast<unsigned char>(c)))
			out += char(toupper(static_cast<unsigned char>(c)));
	return out;
}
} // namespace

namespace
{
// The list screen. draw_behind: the picture under the box; apply: hands the list's choices on (and saves them),
// returns how many are on and counts in *bad the codes that can't be read.
void CheatList(std::vector<cheats::Cheat>& list, const std::string& matched, bool over_game,
	const std::function<void()>& draw_behind, const std::function<int(int*)>& apply)
{
	using namespace ui;
	constexpr int W = ps5video::kWidth;
	constexpr int H = ps5video::kHeight;
	NavReader nav;
	int sel = list.empty() ? 0 : 1;
	std::string toast;
	bool toast_bad = false;
	double toast_until = 0;
	auto Toast = [&](const std::string& t, bool bad) {
		toast = t;
		toast_bad = bad;
		toast_until = Now() + 2.5;
	};
	auto Apply = [&]() {
		int bad = 0;
		const int on = apply(&bad);
		char buf[128];
		if (bad)
			snprintf(buf, sizeof(buf), T("%d on, %d code(s) could not be read"), on, bad);
		else
			snprintf(buf, sizeof(buf), T("%d cheat(s) on"), on);
		Toast(buf, bad != 0);
	};

	for (;;)
	{
		std::vector<Row> rows;
		rows.push_back({T("+ Add a Game Genie / raw code..."), ""});
		for (const cheats::Cheat& c : list)
		{
			std::string label = c.desc.empty() ? c.code : c.desc;
			if (c.custom)
				label = "* " + label;
			Row r{label, T(c.on ? "On" : "Off")};
			r.plain = true;
			rows.push_back(r);
		}
		sel = std::min(sel, int(rows.size()) - 1);

		std::string title = std::string(T("Cheats")) + " - ";
		title += matched.empty() ? std::string(T("none found for this game")) : matched;

		draw_behind();
		DrawOptionBox(title.c_str(), rows, sel, over_game);

		// the selected cheat's code, and the help line
		char info[256];
		if (sel > 0)
			snprintf(info, sizeof(info), "%s", list[size_t(sel - 1)].code.c_str());
		else
			snprintf(info, sizeof(info), T("%zu games in the cheat collection (libretro-database)"), cheats::GameCount());
		ps5video::FillRect(0, H - 160, W, 120, kPanel);
		DrawText(60, H - 145, FitText(info, 3, W - 120).c_str(), 3, kDim);
		const std::string help = std::string(icon::Cross) + " " + T("On / off") + "    " + icon::Triangle + " " +
			T("All off") + "    " + icon::Square + " " + T("Delete own code") + "    " + icon::Circle + " " + T("Back");
		DrawText(60, H - 100, FitText(help, 3, W - 120).c_str(), 3, kText);
		if (!toast.empty() && Now() < toast_until)
		{
			const int tw = TextWidth(toast.c_str(), 3);
			ps5video::FillRect((W - tw) / 2 - 30, 30, tw + 60, 70, toast_bad ? ps5video::Rgb(150, 40, 40) : kSel);
			DrawText((W - tw) / 2, 50, toast.c_str(), 3, kText);
		}
		Present();

		const Nav n = nav.Read();
		const int count = int(rows.size());
		if (n.up)
			sel = (sel + count - 1) % count;
		if (n.down)
			sel = (sel + 1) % count;
		if (n.pgup || n.left)
			sel = std::max(0, sel - 10);
		if (n.pgdn || n.right)
			sel = std::min(count - 1, sel + 10);
		if (n.back || n.touch || n.menu || n.options)
			return;

		if (n.ok && sel == 0)
		{
			std::string code;
			if (!EditText(T("Code (Game Genie, PAR or AAAA:VV; join with +)"), code, false, 64))
			{
				nav = NavReader();
				continue;
			}
			code = Upper(code);
			std::vector<cheats::Part> parts;
			if (code.empty() || !cheats::Parse(code, &parts))
			{
				nav = NavReader();
				Toast(T("That code can't be read."), true);
				continue;
			}
			nav = NavReader();
			bool dup = false;
			for (size_t i = 0; i < list.size() && !dup; i++)
				if (Upper(list[i].code) == code)
				{
					list[i].on = true; // already in the list: switched on
					sel = int(i) + 1;
					dup = true;
				}
			if (dup)
			{
				Apply();
				continue;
			}
			std::string desc;
			EditText(T("Name for this cheat (optional)"), desc, false, 60);
			nav = NavReader();
			cheats::Cheat c;
			c.code = code;
			c.desc = desc.empty() ? code : desc;
			c.on = true;
			c.custom = true;
			list.insert(list.begin(), c);
			sel = 1;
			Apply();
		}
		else if (n.ok && sel > 0)
		{
			cheats::Cheat& c = list[size_t(sel - 1)];
			c.on = !c.on;
			Apply();
		}
		else if (n.triangle)
		{
			for (cheats::Cheat& c : list)
				c.on = false;
			Apply();
		}
		else if (n.square && sel > 0)
		{
			if (list[size_t(sel - 1)].custom)
			{
				list.erase(list.begin() + (sel - 1));
				Apply();
				Toast(T("Code deleted."), false);
			}
			else
				Toast(T("Only codes you added can be deleted."), true);
		}
	}
}
} // namespace

void CheatsMenu()
{
	CheatList(emu::Cheats(), emu::CheatsMatched(), true,
		[] {
			ps5video::FillRect(0, 0, ps5video::kWidth, ps5video::kHeight, ps5video::Rgb(0, 0, 0));
			emu::RedrawLastFrame();
			ps5video::DarkenRect(0, 0, ps5video::kWidth, ps5video::kHeight);
			ps5video::DarkenRect(0, 0, ps5video::kWidth, ps5video::kHeight);
		},
		[](int* bad) { return emu::ApplyCheats(bad); });
}

void GameCheatsMenu(std::vector<cheats::Cheat>& list, const std::string& matched, const std::string& save_name,
	const std::vector<uint32_t>& behind)
{
	CheatList(list, matched, false,
		[&] {
			memcpy(ps5video::Surface(), behind.data(), behind.size() * 4);
			ps5video::DarkenRect(0, 0, ps5video::kWidth, ps5video::kHeight);
			ps5video::DarkenRect(0, 0, ps5video::kWidth, ps5video::kHeight);
		},
		[&](int* bad) {
			// not running: the choice is saved, and the game starts with it
			int on = 0;
			std::vector<cheats::Part> parts;
			for (const cheats::Cheat& c : list)
				if (c.on)
				{
					if (cheats::Parse(c.code, &parts))
						on++;
					else if (bad)
						(*bad)++;
				}
			cheats::Save(save_name, list);
			return on;
		});
}
} // namespace fe
