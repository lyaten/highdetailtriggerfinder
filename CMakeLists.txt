cmake_minimum_required(VERSION 3.21)
project(HDTriggerFinder VERSION 0.1.3)

add_library(${PROJECT_NAME} SHARED
    src/main.cpp
)

setup_geode_mod(${PROJECT_NAME})
