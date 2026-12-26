# Android sur l'ancien code généré (préparé, rien appliqué)

Constat : generated/rexglue.cmake utilise des chemins fixes "generated/default" (sources.cmake, dossier d'include,
commande codegen + stamp). sources.cmake liste des chemins absolus (CMAKE_CURRENT_LIST_DIR) -> déplaçable.
src/main.cpp inclut "generated/default/wwe12_init.h" (déclarations seulement).

Étape 1 (après le « libre » de Main) : copier port/generated/default -> port/generated_android/default
(robocopy, 268 Mo ; port/generated_android/ à ajouter au .gitignore comme port/generated/).
Étape 2 : port/generated_android/rexglue.cmake = copie de generated/rexglue.cmake avec
  - "generated/default" -> "generated_android/default" (sed),
  - bloc add_custom_command(codegen) remplacé par un simple add_custom_target(wwe12_codegen) vide :
    sur Android on ne régénère JAMAIS (sinon rexglue écrirait dans generated/default du PC).
Étape 3 : port/CMakeLists.txt ligne 17 :
    if(ANDROID AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/generated_android/rexglue.cmake")
        include(generated_android/rexglue.cmake)
        message(STATUS "Android: code généré = generated_android (ancien réglage)")
    else()
        include(generated/rexglue.cmake)
    endif()
  (+ main.cpp : inclure "generated_android/default/wwe12_init.h" sous #if __ANDROID__ si le .h diffère).
  Les natives (generated/native : shaders) restent partagées.
Recompiler Android à neuf (le dossier de build D:/Android/build/game-arm64 est à reconfigurer).
