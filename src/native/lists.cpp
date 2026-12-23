#include "lists.h"

namespace atl::lists {
namespace {
struct Table { u32 from, places; std::vector<int> newest; std::vector<Item> items; };
std::vector<Table> tables; size_t last = 0;             // a handful: two for each view

Table* find(u32 a) {
    a &= 0x1fffff; const auto holds = [&](const Table& t) { return a >= t.from && a < t.from + t.places * 4; };
    if (last < tables.size() && holds(tables[last])) return &tables[last];
    for (last = 0; last < tables.size(); ++last) if (holds(tables[last])) return &tables[last];
    return nullptr;
}
}

void clear(u32 table, u32 places) {
    table &= 0x1fffff; const auto same = [&](const Table& t) { return t.from == table && t.places == places; };
    std::erase_if(tables, [&](const Table& t) { return !same(t) && table < t.from + t.places * 4 && t.from < table + places * 4; });     // the game used this memory for another table before
    for (Table& t : tables) if (same(t)) { t.newest.assign(places, -1); t.items.clear(); return; }
    tables.push_back({table, places, std::vector<int>(places, -1), {}});
}
void add(u32 place, Item&& item) {
    Table* t = find(place); if (!t) return;
    int& newest = t->newest[((place & 0x1fffff) - t->from) / 4]; item.older = newest; newest = int(t->items.size()); t->items.push_back(std::move(item));
}
bool draw(u32 from, std::vector<const Item*>& items) {
    items.clear(); const Table* t = find(from); if (!t) return false;
    for (int i = int(((from & 0x1fffff) - t->from) / 4); i >= 0; --i) for (int n = t->newest[size_t(i)]; n >= 0; n = t->items[size_t(n)].older) items.push_back(&t->items[size_t(n)]);
    return true;
}
void forget() { tables.clear(); last = 0; }
}
