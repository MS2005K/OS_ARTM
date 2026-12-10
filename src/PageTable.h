// PageTable.h - one page table per process (MEMBER 2)
// Entry i says: is virtual page i in RAM (valid) and in which frame?
#pragma once
#include <vector>

namespace artpm {

struct PageEntry {
    bool valid = false;     // true = page is in RAM
    int  frame = -1;        // frame number when valid
};

class PageTable {
public:
    explicit PageTable(int numPages = 0);
    int  size() const;
    bool inRange(int page) const;
    bool isValid(int page) const;
    int  frameOf(int page) const;          // -1 if not in RAM
    void map(int page, int frame);         // mark valid
    void unmap(int page);                  // mark invalid
    int  validCount() const;
    const PageEntry& entry(int page) const;

private:
    std::vector<PageEntry> entries_;
};

}  // namespace artpm
