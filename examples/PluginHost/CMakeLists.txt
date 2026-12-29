cmake_minimum_required(VERSION 3.20)
project(NimPluginHost LANGUAGES CXX)
find_package(Nim 3 CONFIG REQUIRED COMPONENTS UI Plugin)
nim_add_application(NimPluginHost SOURCES WSMain.cpp RESOURCES resources)
