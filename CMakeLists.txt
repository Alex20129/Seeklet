CMAKE_MINIMUM_REQUIRED(VERSION 3.20)
PROJECT(Seeklet)

SET(CMAKE_CXX_FLAGS "-Wall -Wextra -Wpedantic")
SET(CMAKE_AUTOMOC ON)

SET(CMAKE_INCLUDE_CURRENT_DIR ON)

IF(CMAKE_BUILD_TYPE STREQUAL "Debug")
	ADD_COMPILE_OPTIONS(-O0)
ELSE()
	ADD_COMPILE_OPTIONS(-O3)
ENDIF()

FIND_PACKAGE(OpenSSL REQUIRED)
LINK_LIBRARIES(OpenSSL::Crypto)
MESSAGE("OpenSSL version: ${OPENSSL_VERSION}")

FIND_PACKAGE(Qt6 COMPONENTS Core Network Sql WebEngineCore WebEngineWidgets REQUIRED)
LINK_LIBRARIES(Qt6::Core Qt6::Network Qt6::Sql Qt6::WebEngineCore Qt6::WebEngineWidgets)

LINK_LIBRARIES(htmlcxx)

ADD_EXECUTABLE(${CMAKE_PROJECT_NAME}
	main.hpp
	main.cpp
	configuration_keeper.hpp
	configuration_keeper.cpp
	crawler.hpp
	crawler.cpp
	indexer.hpp
	indexer.cpp
	page_metadata.hpp
	page_metadata.cpp
	chromium_cookie.hpp
	chromium_cookie.cpp
	web_page_processor.hpp
	web_page_processor.cpp
	tristarxs_hash.hpp
	tristarxs_hash.cpp)
