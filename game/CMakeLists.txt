dreamcomp_add_port(mspacman
  TITLE "Ms. Pac-Man Maze Madness"
  OUTPUT_NAME mspacman
  SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/../src/mspacman.cpp)
if(WIN32)  # Manifest: UTF-8-Pfade, scharfe Darstellung, lange Pfade
  set(rc ${CMAKE_CURRENT_SOURCE_DIR}/../container/windows.rc)
  set_source_files_properties(${rc} PROPERTIES INCLUDE_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR}/../container
    OBJECT_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/../container/windows.manifest)
  target_sources(mspacman_boot PRIVATE ${rc})
endif()
