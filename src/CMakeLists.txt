add_library(TurtleSerializer SHARED
	TurtleSerializer.h
	qq.c
)

target_include_directories(TurtleSerializer PUBLIC
	"${CMAKE_CURRENT_SOURCE_DIR}"
)


target_link_libraries(TurtleSerializer PRIVATE
	hashtable
	CIriHelper
)
