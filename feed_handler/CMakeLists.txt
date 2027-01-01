add_library(feed_handler INTERFACE)

target_link_libraries(feed_handler
    INTERFACE
        common
)

target_include_directories(feed_handler
    INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}
)