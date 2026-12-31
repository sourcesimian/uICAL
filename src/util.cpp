/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#include "uICAL/cppstl.h"
#include "uICAL/types.h"
#include "uICAL/util.h"

namespace uICAL {
    namespace {
        InvalidDateMode g_invalidDateMode = InvalidDateMode::SKIP;
    }

    InvalidDateMode getInvalidDateMode() {
        return g_invalidDateMode;
    }

    void setInvalidDateMode(InvalidDateMode mode) {
        g_invalidDateMode = mode;
    }

    Joiner::Joiner(char delim)
    : delim(delim)
    {}

    ostream& Joiner::out() {
        return this->stm;
    }

    Joiner& Joiner::next() {
        if (this->stm.empty()) {
            this->values.push_back(string());
        } else {
            this->values.push_back(this->stm.str());
            this->stm.clear();
        }
        return *this;
    }

    void Joiner::str(ostream& out) const {
        bool started = false;
        for (const string& value : this->values) {
            if (started) out << this->delim;
            else started = true;
            out << value;
        }
    }
}
