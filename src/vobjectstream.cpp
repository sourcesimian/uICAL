/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#include "uICAL/cppstl.h"
#include "uICAL/types.h"
#include "uICAL/error.h"
#include "uICAL/util.h"
#include "uICAL/logging.h"
#include "uICAL/vline.h"
#include "uICAL/vlinestream.h"
#include "uICAL/vobject.h"
#include "uICAL/vobjectstream.h"

namespace uICAL {
    VObjectStream::VObjectStream(VLineStream& stm, size_t maxDepth)
    : stm(stm)
    , useLine([](const string&, const string&) { return true; })
    , maxDepth(maxDepth >= 2 ? maxDepth : 2)
    {
        this->wireLineFilter();
    }

    VObjectStream::VObjectStream(VLineStream& stm, lineP_t useLine, size_t maxDepth)
    : stm(stm)
    , useLine(std::move(useLine))
    , maxDepth(maxDepth >= 2 ? maxDepth : 2)
    {
        this->wireLineFilter();
    }

    void VObjectStream::wireLineFilter() {
        // Filter lines BEFORE unfolding based on the currently active component on activeStack.
        this->stm.setFilter([this](const char* propName, size_t propNameLen) -> bool {
            if (this->activeStack.empty()) {
                return true;
            }
            const Frame& top = this->activeStack.back();
            if (!top.obj) {
                // Inside an ignored component (e.g. VALARM) -> skip all lines without unfolding
                return false;
            }
            string upperProp;
            upperProp.reserve_cap(propNameLen);
            for (size_t i = 0; i < propNameLen; ++i) {
                unsigned char c = static_cast<unsigned char>(propName[i]);
                char uc = (c >= 'a' && c <= 'z') ? static_cast<char>(c - ('a' - 'A')) : static_cast<char>(c);
                upperProp.append_raw(&uc, 1);
            }
            return this->useLine(top.name, upperProp);
        });
    }

    Status VObjectStream::nextObjectName(string& outName) {
        outName.clear();
        this->lastEndTag_.clear();

        VLine_ptr line;
        Status st;
        if (!this->stm.next(line, st)) {
            if (!st.ok()) return st;
            log_error("Parse error: %s", "Empty stream");
            return Status::error(ErrorCode::PARSE_ERROR, "Parse error, empty stream");
        }

        if (line->name == "END") {
            this->lastEndTag_ = line->value.to_upper();
            log_trace("Final component: %s", line->as_str().c_str());
            return Status::OK();
        }

        if (line->name != "BEGIN") {
            // Skip stray top-level properties (e.g. X-WR-* properties placed after VEVENTs)
            log_error("Parse error, expected BEGIN: %s", line->as_str().c_str());
            return Status::error(ErrorCode::PARSE_ERROR, string("Parse error, expected BEGIN: ") + line->as_str());
        }

        outName = line->value.to_upper();
        log_trace("Component BEGIN: %s", outName.c_str());
        return Status::OK();
    }

    Status VObjectStream::loadObjectIterative(const string& rootName, VObject_ptr& rootObj, bool recurse) {
        this->activeStack.clear();
        this->activeStack.push_back(Frame{rootName, rootObj});

        while (!this->activeStack.empty()) {
            VLine_ptr line;
            Status st;
            if (!this->stm.next(line, st)) {
                this->activeStack.clear();
                if (!st.ok()) return st;
                log_error("%s", "Parse error, unexpected end of ICAL");
                return Status::error(ErrorCode::PARSE_ERROR, "Parse error, unexpected end of ICAL");
            }

            if (line->name == "BEGIN") {
                bool atRoot = (this->activeStack.size() == 1);
                if (atRoot && !recurse && this->activeStack.back().obj != nullptr) {
                    this->stm.repeatLine();
                    this->activeStack.clear();
                    return Status::OK();
                }

                if (this->activeStack.size() >= this->maxDepth) {
                    this->activeStack.clear();
                    return Status::error(ErrorCode::PARSE_ERROR, "Parse error, maximum component nesting depth exceeded");
                }

                string childName = line->value.to_upper();
                VObject_ptr child = nullptr;
                // Only construct child VObject if parent is kept (or we're skipping an ignored root)
                // AND useLine accepts this child component
                if (this->activeStack.back().obj != nullptr && this->useLine(childName, string::none())) {
                    child = new_ptr<VObject>();
                    child->name = childName;
                    log_trace("Use component: %s", childName.c_str());
                } else {
                    log_trace("Ignore component: %s", childName.c_str());
                }
                this->activeStack.push_back(Frame{childName, child});
            } else if (line->name == "END") {
                string endName = line->value.to_upper();
                Frame finished = this->activeStack.back();
                if (finished.name != endName) {
                    this->activeStack.clear();
                    string msg = string("Mismatch for: \"") + finished.name + string("\": ") + line->as_str();
                    log_error("%s", msg.c_str());
                    return Status::error(ErrorCode::PARSE_ERROR, msg);
                }
                this->activeStack.pop_back();
                log_trace("Component END: %s", endName.c_str());

                if (!this->activeStack.empty() && this->activeStack.back().obj && finished.obj) {
                    this->activeStack.back().obj->children.push_back(finished.obj);
                }
            } else {
                Frame& top = this->activeStack.back();
                if (top.obj && this->useLine(top.name, line->name)) {
                    top.obj->lines.push_back(line);
                    log_trace("Use line: %s", line->as_str().c_str());
                } else {
                    log_trace("Ignore line: %s", line->as_str().c_str());
                }
            }
        }

        return Status::OK();
    }

    Status VObjectStream::nextObject(bool recurse, VObject_ptr& outObj) {
        outObj = nullptr;
        while (true) {
            this->activeStack.clear();
            string objName;
            Status st = this->nextObjectName(objName);
            if (!st.ok()) {
                return st;
            }
            if (objName.empty()) {
                return Status::OK();
            }

            VObject_ptr obj = nullptr;
            if (this->useLine(objName, string::none())) {
                obj = new_ptr<VObject>();
                obj->name = objName;
            }

            st = this->loadObjectIterative(objName, obj, recurse);
            if (!st.ok()) {
                return st;
            }
            if (obj) {
                outObj = obj;
                return Status::OK();
            }
        }
    }

    VObject_ptr VObjectStream::nextObject(bool recurse) {
        VObject_ptr obj;
        Status st = this->nextObject(recurse, obj);
        if (!st.ok()) {
            #if UICAL_EXCEPTIONS_ENABLED
                throw ParseError(st.message);
            #endif
            return nullptr;
        }
        return obj;
    }
}
