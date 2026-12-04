// fceuxs5 frontend: cheats -- the codes of libretro-database's NES cheat collection (built into the app,
// assets/cheats/nes_cheats.z, CC BY-SA 4.0), found for the running game by its No-Intro name (from its CRC, so a
// renamed file still finds them), plus codes the player types in. Game Genie (6 or 8 letters), Pro Action Replay
// (8 hex digits) and raw "AAAA:VV" / "AAAA?CC:VV" codes; several joined with "+".
//
// What is switched on is remembered per game: /data/fceuxs5/cheats/<game>.txt.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>
#include <vector>

namespace fe
{
namespace cheats
{
struct Cheat
{
	std::string desc;
	std::string code;
	bool on = false;
	bool custom = false; // typed in by the player
};

// The cheats for a game: from the collection (by its No-Intro name, else by its title), with the player's own and
// the remembered on / off. *matched: the collection's name for it ("" when it has none).
std::vector<Cheat> ForGame(const std::string& nointro, const std::string& file_base, const std::string& save_name,
	std::string* matched);
void Save(const std::string& save_name, const std::vector<Cheat>& list);
size_t GameCount(); // games in the collection

// A code's parts in FCEUX's terms; false for a code it can't read.
struct Part
{
	unsigned addr;
	int value;
	int compare; // -1 none
	int type;    // FCEUX: 1 = the value replaces what the game reads (Game Genie), 0 = written to RAM every frame
};
bool Parse(const std::string& code, std::vector<Part>* parts);
} // namespace cheats
} // namespace fe
