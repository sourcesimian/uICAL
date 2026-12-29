// Example: Iterate upcoming events in a date window using both the
// single-pass streaming API and the in-memory Calendar + CalendarIter API.

#include <fstream>
#include <iostream>
#include <vector>
#include <uICAL.h>

int main() {
    // 1. Single-pass streaming API (constant memory, non-throwing)
    {
        std::ifstream fstm("test/data/ical_events.txt");
        uICAL::istream_stl istm(fstm);

        uICAL::DateTime begin("20190901T102000Z");
        uICAL::DateTime end("20190930T103000Z");

        std::vector<uICAL::CalendarEntry> upcoming;
        uICAL::Status st = uICAL::Calendar::collectUpcoming(istm, begin, end, 10, upcoming);
        if (!st.ok()) {
            std::cerr << "Stream error: " << st.message << std::endl;
            return 1;
        }
        for (const auto& entry : upcoming) {
            std::cout << entry.start().as_str() << " " << entry.summary() << std::endl;
        }
    }

    // 2. Full in-memory API (when querying multiple windows against the same calendar)
    {
        std::ifstream fstm("test/data/ical_events.txt");
        uICAL::istream_stl istm(fstm);

        auto cal = uICAL::Calendar::load(istm);
        uICAL::DateTime begin("20190901T102000Z");
        uICAL::DateTime end("20190930T103000Z");

        auto calIt = uICAL::new_ptr<uICAL::CalendarIter>(cal, begin, end);
        while (calIt->next()) {
            std::cout << calIt->current()->start().as_str() << " "
                      << calIt->current()->summary() << std::endl;
        }
    }
    return 0;
}
