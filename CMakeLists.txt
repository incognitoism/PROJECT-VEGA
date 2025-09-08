

cmake_minimum_required(VERSION 3.10)
project(mySingleFileSim)


find_package(Geant4 REQUIRED)


include(${Geant4_USE_FILE})

add_executable(myApp main.cc)

# Link the exe
target_link_libraries(myApp ${Geant4_LIBRARIES})

