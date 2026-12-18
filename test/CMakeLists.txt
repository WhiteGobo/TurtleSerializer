include(CTest)
set(basename "TurtleSerializer::")

add_executable(TurtleSerializer_testa
	testa.c
)


target_link_libraries(TurtleSerializer_testa PRIVATE
	TurtleSerializer
	CInterfaceOxTTL
)


foreach(x IN ITEMS "00" "05" "27" "30" "js12")
	set(testname "${basename}test${x}")
	add_test(NAME ${testname}
		COMMAND TurtleSerializer_testa
		ARGS
		"--premise" "${CMAKE_CURRENT_SOURCE_DIR}/data${x}.ttl"
	)
	set_property(TEST "${testname}" PROPERTY LABELS "TurtleSerializer")
endforeach()

add_executable(TurtleSerializer_testb
	testb.c
)


target_link_libraries(TurtleSerializer_testb PRIVATE
	TurtleSerializer
)


foreach(x IN ITEMS "00")
	set(testname "${basename}testb${x}")
	add_test(NAME ${testname}
		COMMAND TurtleSerializer_testb
		ARGS
		"--test${x}"
	)
	set_property(TEST "${testname}" PROPERTY LABELS "TurtleSerializer")
endforeach()
