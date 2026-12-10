#include "ccPickingHubBinding.h"

#include <pybind11/pybind11.h>

#include <ccPickingHub.h>
#include <ccPickingListener.h>

#include <map>

namespace py = pybind11;
using namespace pybind11::literals;

namespace
{
struct PickingHubRegistration
{
    QMetaObject::Connection destroyedConnection;
    std::map<ccPickingListener *, py::object> listeners;
};

std::map<ccPickingHub *, PickingHubRegistration> registeredHubs;
bool shuttingDown = false;
} // namespace

void Runtime::clearPythonPickingListeners()
{
    shuttingDown = true;
    while (!registeredHubs.empty())
    {
        auto registration = registeredHubs.extract(registeredHubs.begin());
        auto *hub = registration.key();
        QObject::disconnect(registration.mapped().destroyedConnection);
        for (const auto &entry : registration.mapped().listeners)
        {
            hub->removeListener(entry.first);
        }
    }
}

// Trampoline class to allow Python classes to inherit from ccPickingListener
class PickingListenerTrampoline : public ccPickingListener
{
  public:
    /* Inherit the constructors */
    using ccPickingListener::ccPickingListener;

    virtual ~PickingListenerTrampoline() = default;

    void onItemPicked(const PickedItem &pickedItem) override
    {
        PYBIND11_OVERRIDE_PURE(void,              /* Return type */
                               ccPickingListener, /* Parent class */
                               onItemPicked, /* Name of function in C++ (must match Python name) */
                               pickedItem    /* Argument(s) */
        );
    }
};

void define_ccPickingHub(py::module &m)
{
    shuttingDown = false;
    py::class_<ccPickingListener, PickingListenerTrampoline> listenerClass(
        m, "ccPickingListener", R"doc(
        Point/triangle picking listener interface
        
        .. code:: Python

            import pycc

            class PickingListener(pycc.ccPickingListener):
                def __init__(self):
                    super().__init__()
        )doc");
    listenerClass.def(py::init<>())
        .def("onItemPicked",
             &ccPickingListener::onItemPicked,
             "pi"_a,
             R"doc(Method called whenever an item is picked)doc");

    py::class_<ccPickingListener::PickedItem>(listenerClass, "PickedItem")
        .def_readonly("clickPoint",
                      &ccPickingListener::PickedItem::clickPoint,
                      R"doc(Position of the user click)doc")
        .def_readonly("entity",
                      &ccPickingListener::PickedItem::entity,
                      R"doc(Picked entity (if any))doc",
                      py::return_value_policy::reference)
        .def_readonly("itemIndex",
                      &ccPickingListener::PickedItem::itemIndex,
                      R"doc(e.g. point or triangle index)doc")
        .def_readonly(
            "P3D", &ccPickingListener::PickedItem::P3D, R"doc(Picked point in 3D (if any))doc")
        .def_readonly("uvw",
                      &ccPickingListener::PickedItem::uvw,
                      R"doc(Picked point barycentric coordinates (if picked on a triangle))doc")
        .def_readonly(
            "entityCenter",
            &ccPickingListener::PickedItem::entityCenter,
            R"doc(The point doesn't correspond to a real 'item' but to the entity center)doc");

    py::class_<ccPickingHub>(m, "ccPickingHub", R"doc(Point/triangle picking hub)doc")
        .def("listenerCount",
             &ccPickingHub::listenerCount,
             R"doc(Returns the number of currently registered listeners)doc")
        .def(
            "addListener",
            [](ccPickingHub &self,
               py::object &pyListener,
               bool exclusive = false,
               bool autoStartPicking = true,
               ccGLWindowInterface::PICKING_MODE mode =
                   ccGLWindowInterface::POINT_OR_TRIANGLE_PICKING)
            {
                if (shuttingDown)
                {
                    throw std::runtime_error("Python picking listeners are shutting down");
                }
                auto &listener = pyListener.cast<ccPickingListener &>();
                auto [hub, newHub] = registeredHubs.try_emplace(&self);
                if (newHub)
                {
                    hub->second.destroyedConnection =
                        QObject::connect(&self,
                                         &QObject::destroyed,
                                         [key = &self]()
                                         {
                                             py::gil_scoped_acquire gil;
                                             // Unlink before releasing Python references, which can
                                             // run finalizers.
                                             auto registration = registeredHubs.extract(key);
                                         });
                }

                // Retain the Python subclass before exposing its pointer to the hub.
                auto &listeners = hub->second.listeners;
                const auto [entry, inserted] = listeners.try_emplace(&listener, pyListener);
                if (!self.addListener(&listener, exclusive, autoStartPicking, mode))
                {
                    if (inserted)
                    {
                        listeners.erase(entry);
                    }
                    throw std::runtime_error("Failed to add listener");
                }
            },
            "listener"_a,
            "exclusive"_a = false,
            "autoStartPicking"_a = true,
            "mode"_a = ccGLWindowInterface::POINT_OR_TRIANGLE_PICKING,
            R"doc(
            Adds a listener

            Parameters
            ----------

            listener: listener to be registered
            exclusive: prevents new listeners from registering
            autoStartPicking: automatically enables the picking mode on the active window (if any)
            mode: sets the picking mode (warning: may be rejected if another listener is currently registered with another mode)

            Raises
            ------

            RuntimeError: if failed to add listener
            )doc")
        .def(
            "removeListener",
            [](ccPickingHub &self, py::object &pyListener, bool autoStopPickingIfLast = true)
            {
                auto &listener = pyListener.cast<ccPickingListener &>();
                const auto hub = registeredHubs.find(&self);
                if (hub == registeredHubs.end())
                {
                    return;
                }
                auto entry = hub->second.listeners.extract(&listener);
                if (!entry.empty())
                {
                    self.removeListener(&listener, autoStopPickingIfLast);
                }
            },
            "listener"_a,
            "autoStopPickingIfLast"_a = true,
            R"doc(
                 Removes a listener

                 Parameters
                 ----------

                listener: listener to be removed
                autoStopPickingIfLast: automatically disables the picking mode on the active window (if any) if no other listener is registered
            )doc")
        .def("togglePickingMode",
             &ccPickingHub::togglePickingMode,
             "state"_a,
             R"doc(Manual start / stop of the picking mode on the active window)doc")
        .def("activeWindow",
             &ccPickingHub::activeWindow,
             R"doc(Returns the currently active window)doc")
        .def(
            "isLocked",
            &ccPickingHub::isLocked,
            R"doc(Returns whether the picking hub is locked  (i.e. an exclusive listener is registered))doc");
}