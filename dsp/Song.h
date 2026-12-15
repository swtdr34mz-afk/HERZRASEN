/* SONG MODE: a list of rows (pattern, how often), played in turn and from the top again at the end.
   Plain C++, no JUCE: the processor keeps one (changed only under its lock), the tests use it as it is. */
#pragma once
#include <cstdlib>
#include <string>
#include <vector>

struct Song
{
    struct Row { int pat = 0; int reps = 1; };
    std::vector<Row> rows;
    int row = 0, rep = 0;                       /* where it is now */

    bool empty() const { return rows.empty(); }
    void restart() { row = 0; rep = 0; }
    int first() const { return rows.empty() ? -1 : rows[0].pat; }

    /* at the end of a pattern: the pattern that plays next */
    int advance()
    {
        if (rows.empty()) return -1;
        if (row >= (int)rows.size()) row = 0;
        if (++rep >= (rows[(size_t)row].reps < 1 ? 1 : rows[(size_t)row].reps)) { rep = 0; row = (row + 1) % (int)rows.size(); }
        return rows[(size_t)row].pat;
    }

    /* the patterns as they were picked: the same one again in a row counts as one more repeat (up to 64) */
    static Song fromPicks(const std::vector<int> &picks)
    {
        Song s;
        for (int p : picks) {
            if (!s.rows.empty() && s.rows.back().pat == p && s.rows.back().reps < 64) ++s.rows.back().reps;
            else if (s.rows.size() < 99) s.rows.push_back({ p, 1 });
        }
        return s;
    }

    /* saved as "pattern:repeats,..." */
    std::string toString() const
    {
        std::string out;
        for (auto &r : rows) { if (!out.empty()) out += ","; out += std::to_string(r.pat) + ":" + std::to_string(r.reps); }
        return out;
    }
    static Song parse(const std::string &txt, int npat)
    {
        Song s;
        size_t i = 0;
        while (i < txt.size() && s.rows.size() < 99) {
            size_t e = txt.find(',', i); if (e == std::string::npos) e = txt.size();
            const std::string item = txt.substr(i, e - i);
            const size_t c = item.find(':');
            if (!item.empty()) {
                int p = std::atoi(item.substr(0, c).c_str()), r = c == std::string::npos ? 1 : std::atoi(item.substr(c + 1).c_str());
                p = p < 0 ? 0 : p >= npat ? npat - 1 : p;
                r = r < 1 ? 1 : r > 64 ? 64 : r;
                s.rows.push_back({ p, r });
            }
            i = e + 1;
        }
        return s;
    }
};
