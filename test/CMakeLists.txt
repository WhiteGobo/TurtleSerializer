include(CTest)

add_executable(TurtleSerializer_testa
	testa.c
)


target_link_libraries(TurtleSerializer_testa PRIVATE
	TurtleSerializer
	CInterfaceOxTTL
)


foreach(x IN ITEMS "00" "05" "27" "30")
	set(basename "TurtleSerializer::")
	set(testname "${basename}test${x}")
	add_test(NAME ${testname}
		COMMAND TurtleSerializer_testa
		ARGS
		"--premise" "${CMAKE_CURRENT_SOURCE_DIR}/data${x}.ttl"
	)
	set_property(TEST "${testname}" PROPERTY LABELS "TurtleSerializer")
endforeach()
