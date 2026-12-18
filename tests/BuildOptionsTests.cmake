# MSVC builds the project's sources as CP949 with every warning an error: a change that drops one of these options
# lets warnings, '?' literals or re-encoded Korean keys back in unnoticed.
file(READ "${SOURCE_ROOT}/CMakeLists.txt" contents)
string(REGEX REPLACE "#[^\n]*" "" contents "${contents}")
foreach(option "/source-charset:.949" "/execution-charset:.949" "/WX"
               "/we4473" "/we4474" "/we4475" "/we4476" "/we4477" "/we4478"
               "/we4311" "/we4312" "/we4302" "/we4566" "/we4819" "/we4828")
    string(FIND "${contents}" "${option}" found)
    if(found EQUAL -1)
        message(FATAL_ERROR "CMakeLists.txt no longer passes ${option} to MSVC")
    endif()
endforeach()
if(contents MATCHES "/utf-8")
    message(FATAL_ERROR "/utf-8 would re-encode the CP949 literals compared with the game data")
endif()
