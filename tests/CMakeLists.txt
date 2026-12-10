if(WIN32 OR APPLE)
  add_custom_target(
    pytest
    COMMAND ${Python_EXECUTABLE} -m pytest --verbose --cloudcompare_exe
            ${CLOUDCOMPARE_EXECUTABLE_INSTALL_PATH} ${CMAKE_CURRENT_LIST_DIR}
  )
else()
  add_custom_target(
    pytest
    COMMAND
      ${CMAKE_COMMAND} -E env CC_PLUGIN_PATH=${CC_PLUGIN_PATH_VALUE}
      ${Python_EXECUTABLE} -m pytest --verbose --cloudcompare_exe
      ${CLOUDCOMPARE_EXECUTABLE_INSTALL_PATH} ${CMAKE_CURRENT_LIST_DIR}
  )
endif()

add_executable(python_picking_listener_test EXCLUDE_FROM_ALL
  picking_listener_test.cpp
  ../src/Runtime/ccPickingHub.cpp
)
target_link_libraries(python_picking_listener_test PRIVATE CCPluginAPI pybind11::embed)
add_custom_target(test_python_picking_listeners
  COMMAND python_picking_listener_test
  DEPENDS python_picking_listener_test
)
