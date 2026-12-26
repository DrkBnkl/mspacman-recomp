cmake_minimum_required(VERSION 3.24)
project(mspacman_recomp VERSION 0.2.3 LANGUAGES C CXX)
set(DREAMCOMP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/dreamcomp" CACHE PATH "dreamcomp checkout")
# Das Programm uebersetzt das Spiel beim Start aus dem Image des Spielers; zum Bauen braucht es keins.
set(DREAM_JIT ON CACHE BOOL "Translate the game at start (OFF: at build time, needs game/extracted)")
add_subdirectory(${DREAMCOMP_DIR} dreamcomp)
add_subdirectory(game)
