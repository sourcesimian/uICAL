/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#ifndef uical_util_h
#define uical_util_h

#include <utility>
#include <vector>
#include "uICAL/types.h"

namespace uICAL {
    class Joiner {
        public:
            explicit Joiner(char delim);

            ostream& out();
            Joiner& next();

            void str(ostream& out) const;

        private:
            char delim;
            ostream stm;
            std::vector<string> values;
    };

    template <typename A, typename B>
    void unpack(const std::pair<A, B>& p, A &a, B &b) {
        a = p.first;
        b = p.second;
    }

    template <typename I>
    bool toVectorStrict(const string& value, std::vector<I>& out) {
        out.clear();
        bool ok = true;
        value.tokenize(',', [&](const string& part) {
            if (!ok) return;
            int v = 0;
            if (!part.parse_int(v)) {
                ok = false;
                return;
            }
            out.push_back(static_cast<I>(v));
        });
        return ok && !out.empty();
    }

    template <typename I>
    ostream& operator << (ostream& out, const std::vector<I>& ia) {
        Joiner values(',');
        for (const I& value : ia) {
            values.out() << value;
            values.next();
        }
        values.str(out);
        return out;
    }
}
#endif
