# Vulkan auf der PS4: der Treiber (RADV aus ps4-kit) wird eingebunden, einen Lader gibt es nicht. Die Funktionen, die das
# Programm beim Namen ruft, kommen aus vulkan_calls.cpp (scripts/vulkan-calls.py).
set(Vulkan_FOUND TRUE)
if(NOT TARGET Vulkan::Vulkan)
  add_library(Vulkan::Vulkan INTERFACE IMPORTED GLOBAL)
  target_include_directories(Vulkan::Vulkan INTERFACE ${PS4_MESA_SRC}/include)
endif()
