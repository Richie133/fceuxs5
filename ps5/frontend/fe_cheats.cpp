// fceuxs5 frontend: cheats (fe_cheats.h).
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "fe_cheats.h"

#include "fceux_ps5.h"

#include "OrbisPaths.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <set>
#include <unordered_map>
#include <zlib.h>

#define FCEUXS5_INCBIN(sym, path)                                                                                  \
	__asm__(".section .rodata\n"                                                                               \
			".balign 16\n"                                                                                     \
			".global " #sym "_begin\n" #sym "_begin:\n"                                                        \
			".incbin \"" path "\"\n"                                                                           \
			".global " #sym "_end\n" #sym "_end:\n"                                                            \
			".previous\n");                                                                                    \
	extern "C" const unsigned char sym##_begin[];                                                              \
	extern "C" const unsigned char sym##_end[];

FCEUXS5_INCBIN(fceuxs5_cheats, FE_CHEATS_FILE)

namespace fe
{
namespace cheats
{
namespace
{
struct Block
{
	std::string name; // No-Intro
	size_t begin = 0, end = 0; // its lines in the text
};

struct Db
{
	std::once_flag once;
	std::string text;
	std::vector<Block> blocks;
	std::unordered_map<std::string, size_t> by_name;              // exact
	std::unordered_map<std::string, std::vector<size_t>> by_title; // normalised title
};

Db& D()
{
	static Db* d = new Db();
	return *d;
}

// "Legend of Zelda, The (USA) (Rev 1)" -> "legendofzelda"
std::string Normalise(const std::string& name)
{
	std::string t;
	int depth = 0;
	for (char c : name)
	{
		if (c == '(' || c == '[')
			depth++;
		else if (c == ')' || c == ']')
			depth = std::max(0, depth - 1);
		else if (depth == 0)
			t += c;
	}
	std::string lower;
	for (char c : t)
		lower += char(tolower(static_cast<unsigned char>(c)));
	for (const char* art : {", the", ", a", ", an"})
	{
		const size_t p = lower.find(art);
		if (p != std::string::npos)
			lower.erase(p, strlen(art));
	}
	if (lower.rfind("the ", 0) == 0)
		lower.erase(0, 4);
	std::string out;
	for (char c : lower)
		if (isalnum(static_cast<unsigned char>(c)))
			out += c;
	return out;
}

void Load()
{
	Db& d = D();
	std::call_once(d.once, [&] {
		const size_t zsize = size_t(fceuxs5_cheats_end - fceuxs5_cheats_begin);
		uLongf size = 8u << 20;
		d.text.resize(size);
		if (uncompress(reinterpret_cast<Bytef*>(&d.text[0]), &size, fceuxs5_cheats_begin, uLong(zsize)) != Z_OK)
		{
			OrbisLog("[cheats] the built-in collection can't be unpacked");
			d.text.clear();
			return;
		}
		d.text.resize(size);
		size_t pos = 0;
		while (pos < d.text.size())
		{
			const size_t nl = d.text.find('\n', pos);
			const size_t eol = nl == std::string::npos ? d.text.size() : nl;
			if (d.text[pos] == '#')
			{
				if (!d.blocks.empty())
					d.blocks.back().end = pos;
				Block b;
				b.name = d.text.substr(pos + 1, eol - pos - 1);
				b.begin = eol + 1;
				d.by_name[b.name] = d.blocks.size();
				d.by_title[Normalise(b.name)].push_back(d.blocks.size());
				d.blocks.push_back(b);
			}
			pos = eol + 1;
		}
		if (!d.blocks.empty())
			d.blocks.back().end = d.text.size();
		OrbisLog("[cheats] collection: %zu games", d.blocks.size());
	});
}

void AddBlock(size_t bi, std::vector<Cheat>& out, std::set<std::string>& seen)
{
	const Db& d = D();
	const Block& b = d.blocks[bi];
	size_t pos = b.begin;
	while (pos < b.end)
	{
		const size_t nl = d.text.find('\n', pos);
		const size_t eol = std::min(nl == std::string::npos ? d.text.size() : nl, b.end);
		const std::string line = d.text.substr(pos, eol - pos);
		const size_t tab = line.find('\t');
		if (tab != std::string::npos)
		{
			Cheat c;
			c.desc = line.substr(0, tab);
			c.code = line.substr(tab + 1);
			std::string key = c.code;
			for (char& ch : key)
				ch = char(toupper(static_cast<unsigned char>(ch)));
			std::vector<Part> parts;
			if (Parse(c.code, &parts) && seen.insert(key).second) // a few entries of the collection are malformed
				out.push_back(c);
		}
		pos = eol + 1;
	}
}

std::string SavePath(const std::string& save_name)
{
	return OrbisDir("cheats") + "/" + save_name + ".txt";
}

std::string Upper(std::string s)
{
	for (char& c : s)
		c = char(toupper(static_cast<unsigned char>(c)));
	return s;
}

bool IsHex(const std::string& s)
{
	return !s.empty() && std::all_of(s.begin(), s.end(), [](char c) { return isxdigit(static_cast<unsigned char>(c)) != 0; });
}
} // namespace

size_t GameCount()
{
	Load();
	return D().blocks.size();
}

std::vector<Cheat> ForGame(const std::string& nointro, const std::string& file_base, const std::string& save_name,
	std::string* matched)
{
	Load();
	Db& d = D();
	std::vector<Cheat> out;
	std::set<std::string> seen;
	std::vector<size_t> picks;
	// the exact version (its No-Intro name from the CRC, else the file's own name when it is a No-Intro name): only
	// its codes, as another region's or revision's Game Genie codes can break the game
	for (const std::string& n : {nointro, file_base})
	{
		auto exact = n.empty() ? d.by_name.end() : d.by_name.find(n);
		if (exact != d.by_name.end())
		{
			picks.push_back(exact->second);
			break;
		}
	}
	for (const std::string& n : {nointro, file_base})
	{
		if (!picks.empty() || n.empty())
			break;
		auto it = d.by_title.find(Normalise(n));
		if (it == d.by_title.end())
			continue;
		// a version the collection doesn't name: every region's and revision's codes, USA first
		for (size_t bi : it->second)
		{
			const std::string& bn = d.blocks[bi].name;
			if (bn.find("(Game Genie)") != std::string::npos || bn.find("(Action Replay)") != std::string::npos)
				continue; // the cheat device's own cartridge
			picks.push_back(bi);
		}
		std::stable_sort(picks.begin(), picks.end(), [&](size_t a, size_t b) {
			return (d.blocks[a].name.find("(USA)") != std::string::npos) >
				(d.blocks[b].name.find("(USA)") != std::string::npos);
		});
	}
	if (matched)
		*matched = picks.empty() ? "" : d.blocks[picks[0]].name;
	for (size_t bi : picks)
		AddBlock(bi, out, seen);

	// the player's own codes and what is switched on: "on<TAB>code" and "custom<TAB>on|off<TAB>code<TAB>description"
	FILE* f = fopen(SavePath(save_name).c_str(), "r");
	if (f)
	{
		char buf[1024];
		std::set<std::string> on;
		std::vector<Cheat> customs;
		while (fgets(buf, sizeof buf, f))
		{
			std::string line(buf);
			while (!line.empty() && (line.back() == '\n' || line.back() == '\r'))
				line.pop_back();
			if (line.rfind("on\t", 0) == 0)
				on.insert(Upper(line.substr(3)));
			else if (line.rfind("custom\t", 0) == 0)
			{
				const size_t a = line.find('\t', 7);
				const size_t b = a == std::string::npos ? a : line.find('\t', a + 1);
				if (a == std::string::npos)
					continue;
				Cheat c;
				c.custom = true;
				c.on = line.compare(7, a - 7, "on") == 0;
				c.code = line.substr(a + 1, b == std::string::npos ? std::string::npos : b - a - 1);
				c.desc = b == std::string::npos ? c.code : line.substr(b + 1);
				if (seen.insert(Upper(c.code)).second)
					customs.push_back(c);
			}
		}
		fclose(f);
		out.insert(out.begin(), customs.begin(), customs.end());
		for (Cheat& c : out)
			if (!c.custom && on.count(Upper(c.code)))
				c.on = true;
	}
	return out;
}

void Save(const std::string& save_name, const std::vector<Cheat>& list)
{
	OrbisMkdirs(OrbisDir("cheats"));
	const std::string path = SavePath(save_name), tmp = path + ".tmp";
	bool any = false;
	for (const Cheat& c : list)
		any = any || c.on || c.custom;
	if (!any)
	{
		remove(path.c_str());
		return;
	}
	FILE* f = fopen(tmp.c_str(), "w");
	if (!f)
		return;
	for (const Cheat& c : list)
	{
		if (c.custom)
			fprintf(f, "custom\t%s\t%s\t%s\n", c.on ? "on" : "off", c.code.c_str(), c.desc.c_str());
		else if (c.on)
			fprintf(f, "on\t%s\n", c.code.c_str());
	}
	const bool ok = fflush(f) == 0;
	fclose(f);
	if (ok)
		rename(tmp.c_str(), path.c_str());
}

bool Parse(const std::string& code, std::vector<Part>* parts)
{
	parts->clear();
	size_t pos = 0;
	while (pos <= code.size())
	{
		size_t plus = code.find('+', pos);
		if (plus == std::string::npos)
			plus = code.size();
		std::string p;
		for (char c : code.substr(pos, plus - pos))
			if (!isspace(static_cast<unsigned char>(c)) && c != '-')
				p += char(toupper(static_cast<unsigned char>(c)));
		pos = plus + 1;
		if (p.empty())
			continue;
		Part part{0, 0, -1, 1};
		int a = 0, v = 0, c = -1, type = 1;
		const size_t colon = p.find(':');
		if ((p.size() == 6 || p.size() == 8) && p.find_first_not_of("APZLGITYEOXUKSVN") == std::string::npos &&
			FCEUI_DecodeGG(p.c_str(), &a, &v, &c))
			part = Part{unsigned(a), v, c, 1};
		else if (colon != std::string::npos)
		{
			// AAAA:VV or AAAA?CC:VV
			const std::string left = p.substr(0, colon), val = p.substr(colon + 1);
			const size_t q = left.find('?');
			const std::string addr = q == std::string::npos ? left : left.substr(0, q);
			if (!IsHex(addr) || !IsHex(val) || addr.size() > 4 || val.size() > 2)
				return false;
			part.addr = unsigned(strtoul(addr.c_str(), nullptr, 16));
			part.value = int(strtoul(val.c_str(), nullptr, 16));
			if (q != std::string::npos)
			{
				const std::string cmp = left.substr(q + 1);
				if (!IsHex(cmp) || cmp.size() > 2)
					return false;
				part.compare = int(strtoul(cmp.c_str(), nullptr, 16));
			}
			// RAM is written every frame (the game's own writes undone), ROM is substituted when read
			part.type = part.addr < 0x2000 || (part.addr >= 0x6000 && part.addr < 0x8000) ? 0 : 1;
		}
		else if (p.size() == 8 && IsHex(p) && FCEUI_DecodePAR(p.c_str(), &a, &v, &c, &type))
			part = Part{unsigned(a), v, c, type};
		else
			return false;
		parts->push_back(part);
	}
	return !parts->empty();
}
} // namespace cheats
} // namespace fe
