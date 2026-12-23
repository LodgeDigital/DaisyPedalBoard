#pragma once

namespace bkshepherd {

/** When this firmware was built. build_date.cpp is compiled afresh by every make, so it is always right. */
extern const char *const kBuildDate;
/** Goes up by one with every .bin handed over; shown on the start-up picture. */
extern const char *const kVersion;

} // namespace bkshepherd
