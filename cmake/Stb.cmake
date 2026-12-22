# THE PIN OF THE SINGLE-FILE stb LIBRARIES (public domain or MIT): the commit every one of them is
# taken at and the directory they are downloaded into. Each user names its own file and hash:
# cmake/Ui.cmake (stb_truetype), engine/assets/module.cmake (stb_image, JPEG alone) and
# games/shooters_edge/classic/CMakeLists.txt (stb_vorbis).
#
# Moving the pin: change the commit here and every hash with it, then run each user's tests.
include_guard(GLOBAL)
include(${CMAKE_CURRENT_LIST_DIR}/FetchFile.cmake)

set(GE_STB_COMMIT "003501f6d7a8668ce8b6d875e34dd97ad0d5d5b5")
set(GE_STB_INCLUDE "${GE_DEPS_DIR}/stb-${GE_STB_COMMIT}")
