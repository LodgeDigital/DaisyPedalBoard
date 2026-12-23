#pragma once

namespace bkshepherd::splash {

/** Show the start-up picture (the pedal's name, the dedication and the logo). Takes a little over a
    second, drawn out of sight and shown all at once. Main loop only; nothing else may be kept on the
    screen's off-screen page 1 meanwhile. */
void Show();

/** Whether a finger here is on "Update", top right (or near enough: the words are small). */
bool UpdateAt(int x, int y);

} // namespace bkshepherd::splash
