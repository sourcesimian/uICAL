/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#ifndef uical_vline_h
#define uical_vline_h

#include <map>
#include "uICAL/base.h"
#include "uICAL/types.h"

namespace uICAL {
    class VLine : public Base {
        public:
            VLine() = default;
            explicit VLine(const string& line);

            static bool parse(const char* data, size_t len, VLine& out, string* errorMsg = nullptr);
            static bool parse(const string& line, VLine& out, string* errorMsg = nullptr);

            string name;
            string value;
            string getParam(const string& key) const;
            bool hasParam(const string& key) const;

            void str(ostream& out) const override;

        private:
            bool readParams(const char* data, size_t len, string* errorMsg);

            std::map<string, string> params;
    };
}
#endif
