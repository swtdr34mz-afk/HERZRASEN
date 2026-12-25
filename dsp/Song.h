/* SONG MODE: a list of rows (pattern, how often), played in turn and from the top again at the end.
   Plain C++, no JUCE: the processor keeps one (changed only under its lock), the tests use it as it is. */
#pragma once
#include <cstdlib>
#include <utility>
#include <string>
#include <vector>

struct Song
{
    struct Row { int pat = 0; int reps = 1; int len = 0; };   /* len: the row plays only so many 1/16 steps (0: the whole pattern) */
    std::vector<Row> rows;
    int row = 0, rep = 0;                       /* where it is now */

    bool empty() const { return rows.empty(); }
    void restart() { row = 0; rep = 0; }
    void cue() { rep = -1; }                    /* something else plays now: the row it is on comes next, whole */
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

    /* an edit of one row (the song menu): 0 one more repeat, 1 one less, 2 up, 3 down, 4 insert pat before it,
       5 pat instead, 6 delete; false: nothing changed */
    enum Edit { E_MORE, E_LESS, E_UP, E_DOWN, E_INSERT, E_REPLACE, E_DELETE };
    bool edit(int r, int what, int pat)
    {
        if (r < 0 || r >= (int)rows.size()) return false;
        Row &w = rows[(size_t)r];
        switch (what) {
        case E_MORE: if (w.reps >= 64) return false; ++w.reps; return true;
        case E_LESS: if (w.reps <= 1) return false; --w.reps; return true;
        case E_UP: if (r == 0) return false; std::swap(rows[(size_t)r], rows[(size_t)r - 1]); return true;
        case E_DOWN: if (r + 1 >= (int)rows.size()) return false; std::swap(rows[(size_t)r], rows[(size_t)r + 1]); return true;
        case E_INSERT: if (rows.size() >= 99) return false; rows.insert(rows.begin() + r, Row{ pat, 1 }); return true;
        case E_REPLACE: w.pat = pat; return true;
        case E_DELETE: rows.erase(rows.begin() + r); return true;
        default: return false;
        }
    }

    /* saved as "pattern:repeats,..." */
    std::string toString() const
    {
        std::string out;
        for (auto &r : rows) {
            if (!out.empty()) out += ",";
            out += std::to_string(r.pat) + ":" + std::to_string(r.reps);
            if (r.len > 0) out += ":" + std::to_string(r.len);   /* (old songs have no third number) */
        }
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
                int l = 0;
                const size_t c2 = c == std::string::npos ? std::string::npos : item.find(':', c + 1);
                if (c2 != std::string::npos) { l = std::atoi(item.substr(c2 + 1).c_str()); l = l < 0 ? 0 : l > 256 ? 256 : l; }
                s.rows.push_back({ p, r, l });
            }
            i = e + 1;
        }
        return s;
    }
};
