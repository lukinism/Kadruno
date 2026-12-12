# Windows resolves the private assembly "bin" beside Kadruno.exe.
if(NOT DEFINED RUNTIME_ROOT)
  set(RUNTIME_ROOT "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}")
endif()
set(directory "${RUNTIME_ROOT}/bin")
file(MAKE_DIRECTORY "${directory}")
set(xml [=[<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">
  <assemblyIdentity type="win32" name="bin" version="1.0.0.0"/>
]=])
# Development builds use the Qt SDK on PATH. Only installed builds redirect DLLs.
if(NOT DEVELOPMENT)
  file(GLOB libraries RELATIVE "${directory}" "${directory}/*.dll")
  foreach(dll IN LISTS libraries)
    if(dll MATCHES "^[a-zA-Z0-9._-]+[.][dD][lL][lL]$")
      string(APPEND xml "  <file name=\"${dll}\"/>\n")
    endif()
  endforeach()
endif()
file(WRITE "${directory}/bin.manifest" "${xml}</assembly>\n")
