
get_filename_component(m_source_root "${CMAKE_CURRENT_SOURCE_DIR}" ABSOLUTE)

set(
	m_sources_list
	"${m_source_root}/state_manager.h"
	"${m_source_root}/state_manager.cpp"
	"${m_source_root}/context.h"
)
if(EXISTS "${m_source_root}/game.h" AND NOT APPTYPE STREQUAL "IS_EDITOR")
	list(APPEND m_sources_list "${m_source_root}/game.h")
endif()
source_group("" FILES ${m_sources_list})

file(GLOB_RECURSE m_experimental_contexts_list "${m_source_root}/experimental/*.h" "${m_source_root}/experimental/*.cpp")
source_group("experimental" FILES ${m_experimental_contexts_list})

file(GLOB_RECURSE m_editor_contexts_list "${m_source_root}/editor/*.h" "${m_source_root}/editor/*.cpp")
source_group("editor" FILES ${m_editor_contexts_list})

if(NOT APPTYPE STREQUAL "IS_EDITOR")
	file(GLOB_RECURSE m_game_contexts_list "${m_source_root}/contexts/*.h" "${m_source_root}/contexts/*.cpp")
	source_group("contexts" FILES ${m_game_contexts_list})
endif()

add_library(game ${m_sources_list} ${m_game_contexts_list} ${m_editor_contexts_list} ${m_experimental_contexts_list})
set_property(TARGET game PROPERTY FOLDER "workshop")
