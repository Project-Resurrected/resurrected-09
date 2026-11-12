// warlock::Hide on a fake class map laid out like build 93847's (nodes with children at +8/+0x10, key pointer and length
// at +0x20/+0x28, class id at +0x38, minimum version at +0x50).
#include "warlock.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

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

// The poll loop with a scripted Hide and a fake clock (sleep adds to `ms`; nothing really waits).
struct FakePoll {
	std::vector<warlock::Result> script;  // results in order; the last one repeats
	int calls = 0, finals = 0, statuses = 0;
	long ms = 0;
	bool warn = false;
	std::string last;
	void Run() {
		warlock::PollEnv env;
		env.hide = [this](char* detail, size_t size) {
			std::snprintf(detail, size, "call %d", calls);
			const size_t i = static_cast<size_t>(calls++) < script.size() ? static_cast<size_t>(calls - 1) : script.size() - 1;
			return script[i];
		};
		env.sleep = [this](int n) { ms += n; };
		env.status = [this](const char* text, bool final, bool w) {
			++statuses;
			last = text;
			finals += final ? 1 : 0;
			warn = w;
		};
		warlock::Poll(env);
	}
};

void TestPoll() {
	using R = warlock::Result;
	{
		FakePoll p;
		p.script = {R::NotReady, R::NotReady, R::Hidden};
		p.Run();
		Check(p.calls == 3 && p.finals == 1 && !p.warn && p.last.rfind("on: write applied", 0) == 0, "poll: waits, then reports the write");
		Check(p.ms == 2L * warlock::IntervalMs, "poll: sleeps the interval between tries only");
	}
	{
		FakePoll p;
		p.script = {R::AlreadyHidden};
		p.Run();
		Check(p.calls == 1 && p.ms == 0 && p.last.rfind("on: already hidden", 0) == 0, "poll: already hidden ends at once");
	}
	{
		FakePoll p;
		p.script = {R::Mismatch, R::Mismatch, R::Hidden};
		p.Run();
		Check(p.calls == 3 && p.finals == 1 && !p.warn && p.last.rfind("on:", 0) == 0, "poll: a torn Mismatch is retried and then hides");
	}
	{
		FakePoll p;
		p.script = {R::Mismatch};
		p.Run();
		Check(p.calls == warlock::MismatchTries && p.finals == 1 && p.warn && p.last.rfind("skipped:", 0) == 0,
		      "poll: a Mismatch that stays gives up after MismatchTries, with a warning");
	}
	{
		FakePoll p;
		p.script = {R::Mismatch, R::Mismatch, R::Mismatch, R::Mismatch, R::NotReady, R::Mismatch, R::Mismatch, R::Hidden};
		p.Run();
		Check(p.calls == 8 && p.last.rfind("on:", 0) == 0, "poll: Mismatches are counted in a row; NotReady resets the count");
	}
	{
		FakePoll p;
		p.script = {R::NotReady};
		p.Run();
		Check(p.calls == warlock::Tries && p.finals == 1 && p.warn, "poll: gives up after the cap");
		Check(p.ms == static_cast<long>(warlock::Tries) * warlock::IntervalMs && p.ms == 300000, "poll: the cap is five minutes");
		Check(p.last.find("gave up after 300 s") != std::string::npos, "poll: the status says it gave up");
	}
	{
		FakePoll p;
		p.script = {R::NotReady};
		p.Run();
		Check(p.statuses == warlock::Tries + 1, "poll: one status per try plus the final one");
	}
}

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
	TestPoll();
	return g_failures == 0 ? 0 : 1;
}
