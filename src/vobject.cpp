/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#include "uICAL/cppstl.h"
#include "uICAL/types.h"
#include "uICAL/error.h"
#include "uICAL/util.h"
#include "uICAL/logging.h"
#include "uICAL/vline.h"
#include "uICAL/vobject.h"

namespace uICAL {
    const string& VObject::getName() const {
        return this->name;
    }

    VLine_ptr VObject::getPropertyByName(const string& name) const {
        for (const auto& line : this->lines) {
            if (line->name.equals_icase(name)) {
                return line;
            }
        }
        return nullptr;
    }

    std::vector<VLine_ptr> VObject::getPropertiesByName(const string& name) const {
        std::vector<VLine_ptr> ret;
        for (const auto& line : this->lines) {
            if (line->name.equals_icase(name)) {
                ret.push_back(line);
            }
        }
        return ret;
    }

    VObject::vector VObject::listObjects(const string& name) const {
        VObject::vector ret;
        for (const auto& child : this->children) {
            if (child->name.equals_icase(name)) {
                ret.push_back(child);
            }
        }
        return ret;
    }

    void VObject::str(ostream& out) const {
        out << "BEGIN:" << this->name << uICAL::endl;
        for (const auto& line : this->lines) {
            line->str(out);
            out << uICAL::endl;
        }
        for (const auto& child : this->children) {
            child->str(out);
        }
        out << "END:" << this->name << uICAL::endl;
    }
}
