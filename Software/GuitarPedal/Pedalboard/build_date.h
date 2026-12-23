#pragma once

namespace bkshepherd {

/** When this firmware was built. build_date.cpp is compiled afresh by every make, so it is always right. */
extern const char *const kBuildDate;
/** Shown on the start-up picture and the update page. How it is numbered: PROJECT_NOTES.md, "Firmware versions". */
extern const char *const kVersion;

} // namespace bkshepherd
