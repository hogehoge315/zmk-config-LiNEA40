if(CONFIG_ZMK_POINTING)
  target_sources(app PRIVATE ${CMAKE_CURRENT_LIST_DIR}/src/behavior_encoder_direct_scroll.c)
endif()
