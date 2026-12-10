#include "../src/Runtime/ccPickingHubBinding.h"

#include <pybind11/embed.h>

#include <ccPickingHub.h>

#include <QCoreApplication>

#include <iostream>

namespace py = pybind11;

void define_ccPickingHub(py::module &);

PYBIND11_EMBEDDED_MODULE(picking_test, module)
{
    py::enum_<ccGLWindowInterface::PICKING_MODE>(module, "PickingMode")
        .value("DEFAULT", ccGLWindowInterface::POINT_OR_TRIANGLE_PICKING);
    define_ccPickingHub(module);
    module.def("make_hub", [] { return std::make_unique<ccPickingHub>(nullptr); });
    module.def("dispatch_pick",
               [](ccPickingHub &hub)
               { hub.processPickedItem(nullptr, 42, 0, 0, CCVector3(), CCVector3d()); });
    module.def("shutdown", &Runtime::clearPythonPickingListeners);
}

int main(int argc, char **argv)
{
    QCoreApplication application(argc, argv);
    py::scoped_interpreter interpreter;
    try
    {
        py::exec(R"PY(
import weakref
from picking_test import ccPickingListener, dispatch_pick, make_hub, shutdown

picks = []

class Listener(ccPickingListener):
    def onItemPicked(self, item):
        picks.append(item.itemIndex)

hub = make_hub()
other_hub = make_hub()
listener = Listener()
ref = weakref.ref(listener)
hub.removeListener(listener)
hub.addListener(listener, exclusive=True, autoStartPicking=False)
hub.addListener(listener, exclusive=True, autoStartPicking=False)
other_hub.addListener(listener, autoStartPicking=False)
assert hub.listenerCount() == other_hub.listenerCount() == 1

rejected = Listener()
rejected_ref = weakref.ref(rejected)
try:
    hub.addListener(rejected, autoStartPicking=False)
except RuntimeError:
    pass
else:
    raise AssertionError("an exclusive hub accepted another listener")
del rejected
assert rejected_ref() is None

del listener
assert ref() is not None
dispatch_pick(hub)
assert picks == [42]
hub.removeListener(ref())
hub.removeListener(ref())
assert hub.listenerCount() == 0
assert other_hub.listenerCount() == 1
assert ref() is not None
del other_hub
assert ref() is None

listener = Listener()
ref = weakref.ref(listener)
hub.addListener(listener, autoStartPicking=False)
del listener
shutdown()
assert hub.listenerCount() == 0
assert ref() is None
)PY");
    }
    catch (const py::error_already_set &error)
    {
        std::cerr << error.what() << '\n';
        Runtime::clearPythonPickingListeners();
        return 1;
    }
}
