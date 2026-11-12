// warlock::Hide on a fake class map laid out like build 93847's (nodes with children at +8/+0x10, key pointer and length
// at +0x20/+0x28, class id at +0x38, minimum version at +0x50).
#include "warlock.h"

#include <cstdio>
#include <cstring>

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
	g_failures += ok ? 0 : 1;
}

struct Node {
	alignas(16) uint8_t b[0x60] = {};
	void Set(const char* name, uint8_t id, uint8_t minVersion, Node* left, Node* right) {
		const uint64_t l = reinterpret_cast<uint64_t>(left), r = reinterpret_cast<uint64_t>(right);
		const uint64_t key = reinterpret_cast<uint64_t>(name), len = std::strlen(name);
		std::memcpy(b + 0x8, &l, 8);
		std::memcpy(b + 0x10, &r, 8);
		std::memcpy(b + 0x20, &key, 8);
		std::memcpy(b + 0x28, &len, 8);
		b[0x38] = id;
		b[0x50] = minVersion;
	}
};

struct Map {
	Node end, n[8], extra[30];
	const char* names[8] = {"Amazon", "Assassin", "Barbarian", "Druid", "Necromancer", "Paladin", "Sorceress", "Warlock"};
	// ids in game order: Amazon 0, Sorceress 1, Necromancer 2, Paladin 3, Barbarian 4, Druid 5, Assassin 6, Warlock 7
	void Build(uint8_t warlockId, uint8_t warlockMin, int nodes) {
		const uint8_t ids[8] = {0, 6, 4, 5, 2, 3, 1, warlockId};
		const uint8_t mins[8] = {1, 2, 1, 2, 1, 1, 1, warlockMin};
		std::memset(end.b, 0, sizeof(end.b));
		for (int i = 0; i < 8; ++i) {
			n[i].Set(names[i], ids[i], mins[i], nullptr, nullptr);
		}
		// a lopsided tree: n[3] root; n[1], n[5] under it; the rest below
		n[3].Set(names[3], ids[3], mins[3], &n[1], &n[5]);
		n[1].Set(names[1], ids[1], mins[1], &n[0], &n[2]);
		n[5].Set(names[5], ids[5], mins[5], &n[4], &n[6]);
		n[6].Set(names[6], ids[6], mins[6], nullptr, nodes > 7 ? &n[7] : nullptr);
		if (nodes > 0) {
			const uint64_t root = reinterpret_cast<uint64_t>(&n[3]);
			std::memcpy(end.b, &root, 8);
		}
	}
};

}  // namespace

int main() {
	char d[256];
	{
		Map m;
		m.Build(7, 3, 8);
		Check(warlock::Hide(m.end.b, d, sizeof(d)) == warlock::Result::Hidden, "hides the Warlock");
		Check(m.n[7].b[0x50] == 0, "min version is 0 after the write");
		Check(m.n[0].b[0x50] == 1 && m.n[1].b[0x50] == 2 && m.n[2].b[0x50] == 1, "other classes untouched");
		Check(warlock::Hide(m.end.b, d, sizeof(d)) == warlock::Result::AlreadyHidden, "second call finds it already hidden");
	}
	{
		Map m;
		m.Build(7, 3, 0);
		Check(warlock::Hide(m.end.b, d, sizeof(d)) == warlock::Result::NotReady, "empty map is not ready");
	}
	{
		Map m;
		m.Build(7, 3, 7);
		Check(warlock::Hide(m.end.b, d, sizeof(d)) == warlock::Result::NotReady, "7 of 8 classes is not ready");
		Check(m.n[7].b[0x50] == 3, "nothing written before the map is complete");
	}
	{
		Map m;
		m.Build(6, 3, 8);
		Check(warlock::Hide(m.end.b, d, sizeof(d)) == warlock::Result::Mismatch, "wrong class id is refused");
		Check(m.n[7].b[0x50] == 3, "nothing written on a wrong class id");
	}
	{
		Map m;
		m.Build(7, 2, 8);
		Check(warlock::Hide(m.end.b, d, sizeof(d)) == warlock::Result::Mismatch, "unexpected min version is refused");
		Check(m.n[7].b[0x50] == 2, "nothing written on an unexpected min version");
	}
	{
		Map m;
		m.Build(7, 3, 8);
		const uint64_t bad = 0x10;  // unreadable address
		std::memcpy(m.n[0].b + 0x8, &bad, 8);
		Check(warlock::Hide(m.end.b, d, sizeof(d)) == warlock::Result::NotReady, "an unreadable pointer is not a crash");
	}
	{
		Map m;
		m.Build(7, 3, 8);
		const uint64_t self = reinterpret_cast<uint64_t>(&m.n[0]);
		std::memcpy(m.n[0].b + 0x8, &self, 8);  // a loop
		Check(warlock::Hide(m.end.b, d, sizeof(d)) == warlock::Result::NotReady, "a loop is not endless");
	}
	const int totals[] = {9, 32};
	for (const int total : totals) {
		Map m;
		m.Build(7, 3, 8);
		// chain (total - 8) extra nodes under the Warlock: a walk that reads more than the 8 classes
		const int more = total - 8;
		for (int i = 0; i < more; ++i) {
			m.extra[i].Set("Extra", 9, 1, nullptr, i + 1 < more ? &m.extra[i + 1] : nullptr);
		}
		m.n[7].Set("Warlock", 7, 3, nullptr, &m.extra[0]);
		Check(warlock::Hide(m.end.b, d, sizeof(d)) == warlock::Result::NotReady, "a walk of 9 or 32 nodes is retried");
		Check(m.n[7].b[0x50] == 3, "nothing written on a too-large walk");
	}
	{
		Map m;
		m.Build(7, 3, 8);
		m.n[7].Set("Other", 7, 3, nullptr, nullptr);
		Check(warlock::Hide(m.end.b, d, sizeof(d)) == warlock::Result::Mismatch, "8 nodes without a Warlock is refused");
	}
	{
		Map m;
		m.Build(7, 3, 8);
		const uint64_t self = reinterpret_cast<uint64_t>(&m.n[3]);
		std::memcpy(m.n[7].b + 0x10, &self, 8);  // a cycle back to the root
		Check(warlock::Hide(m.end.b, d, sizeof(d)) == warlock::Result::NotReady, "a cycle back to the root is retried");
	}
	return g_failures == 0 ? 0 : 1;
}
