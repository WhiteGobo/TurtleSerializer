include(FetchContent)

FetchContent_Declare(
	hashtable
	GIT_REPOSITORY https://github.com/WhiteGobo/hashtable
	#CMAKE_CACHE_ARGS -DBUILD_SHARED_LIBS=OFF
	FIND_PACKAGE_ARGS
	#OVERRIDE_FIND_PACKAGE
)
FetchContent_MakeAvailable(hashtable)

FetchContent_Declare(
	CIriHelper
	GIT_REPOSITORY https://github.com/WhiteGobo/CIriHelper.git
	FIND_PACKAGE_ARGS
)
FetchContent_MakeAvailable(CIriHelper)

#testing

FetchContent_Declare(
	CInterfaceOxTTL
	GIT_REPOSITORY https://github.com/WhiteGobo/CInterfaceOxTTL.git
	#GIT_TAG 7f424c76698a0df4b500d30a5917eaa2e038e65a
	FIND_PACKAGE_ARGS
)
FetchContent_MakeAvailable(CInterfaceOxTTL)
