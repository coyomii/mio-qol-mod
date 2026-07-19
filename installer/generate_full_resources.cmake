set(required
    INPUT_DLL INPUT_JSON INPUT_LOADER INPUT_API_DLL INPUT_API_JSON
    INPUT_METHODS INPUT_STRUCTS INPUT_VARIABLES TEMPLATE OUTPUT)
foreach(name IN LISTS required)
    if(NOT DEFINED ${name})
        message(FATAL_ERROR "Missing required variable: ${name}")
    endif()
endforeach()

foreach(name IN ITEMS INPUT_DLL INPUT_JSON INPUT_LOADER INPUT_API_DLL
                      INPUT_API_JSON INPUT_METHODS INPUT_STRUCTS INPUT_VARIABLES
                      TEMPLATE)
    if(NOT EXISTS "${${name}}")
        message(FATAL_ERROR "Installer input does not exist: ${${name}}")
    endif()
endforeach()

foreach(name IN ITEMS INPUT_DLL INPUT_JSON INPUT_LOADER INPUT_API_DLL
                      INPUT_API_JSON INPUT_METHODS INPUT_STRUCTS INPUT_VARIABLES)
    file(TO_CMAKE_PATH "${${name}}" ${name}_PATH)
    file(SHA256 "${${name}}" ${name}_SHA256)
endforeach()

configure_file("${TEMPLATE}" "${OUTPUT}" @ONLY)
