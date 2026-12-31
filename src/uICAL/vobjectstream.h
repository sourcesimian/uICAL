/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#ifndef uical_vobjectstream_h
#define uical_vobjectstream_h

#include <cstddef>
#include <functional>
#include <vector>
#include "uICAL/types.h"

namespace uICAL {
    class VObject;
    class VLineStream;

    // Iterative, depth-bounded VObject pull parser with filter-before-unfold wiring.
    class VObjectStream {
        public:
            using lineP_t = std::function<bool (const string& parent, const string& line)>;

            explicit VObjectStream(VLineStream& stm, size_t maxDepth = 8);
            VObjectStream(VLineStream& stm, lineP_t useLine, size_t maxDepth = 8);

            // Non-throwing API: sets outObj (nullptr on normal END of parent), returns Status.
            Status nextObject(bool recurse, VObject_ptr& outObj);

            // Throwing convenience API (returns nullptr on normal END of parent).
            VObject_ptr nextObject(bool recurse);

            const string& lastEndTag() const { return lastEndTag_; }

        protected:
            struct Frame {
                string name;
                VObject_ptr obj;
            };

            Status nextObjectName(string& outName);
            Status loadObjectIterative(const string& rootName, VObject_ptr& rootObj, bool recurse);
            void wireLineFilter();

            VLineStream& stm;
            lineP_t useLine;
            size_t maxDepth;
            std::vector<Frame> activeStack;
            string lastEndTag_;
    };
}
#endif
