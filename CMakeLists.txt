if(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
  target_sources(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/tab_scroll.c
                             ${CMAKE_CURRENT_SOURCE_DIR}/src/behavior_encoder_direct_scroll.c)
endif()
