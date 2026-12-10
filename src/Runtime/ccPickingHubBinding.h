#pragma once

namespace Runtime
{
// Unregister Python listeners while the interpreter and GUI are still alive.
// Must be called on the GUI thread with the GIL held.
void clearPythonPickingListeners();
} // namespace Runtime
