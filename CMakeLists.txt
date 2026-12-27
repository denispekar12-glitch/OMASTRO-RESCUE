target_link_libraries(OMASTRO_RESCUE PRIVATE
    comctl32
    advapi32
    ole32
    oleaut32
    taskschd
    shell32
)

target_link_libraries(OMASTRO_RESCUE_WINRE PRIVATE
    comctl32
    advapi32
    ole32
    oleaut32
    taskschd
    shell32
)
