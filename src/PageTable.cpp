#include "PageTable.h"

namespace artpm {

PageTable::PageTable(int numPages) : entries_(numPages > 0 ? numPages : 0) {}
int  PageTable::size() const { return static_cast<int>(entries_.size()); }
bool PageTable::inRange(int page) const { return page >= 0 && page < size(); }
bool PageTable::isValid(int page) const { return inRange(page) && entries_[page].valid; }
int  PageTable::frameOf(int page) const { return isValid(page) ? entries_[page].frame : -1; }

void PageTable::map(int page, int frame) {
    if (!inRange(page)) return;
    entries_[page].valid = true;
    entries_[page].frame = frame;
}
void PageTable::unmap(int page) {
    if (!inRange(page)) return;
    entries_[page].valid = false;
    entries_[page].frame = -1;
}
int PageTable::validCount() const {
    int n = 0;
    for (const auto& e : entries_) if (e.valid) ++n;
    return n;
}
const PageEntry& PageTable::entry(int page) const { return entries_[page]; }

}  // namespace artpm
