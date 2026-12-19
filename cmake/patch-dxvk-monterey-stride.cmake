# GeneralsX @build Cursor 26/11/2026
# DXVK has no dxvk.conf switch for dynamic vertex stride. On macOS 12, MoltenVK
# 1.3 advertises extended dynamic state and then rejects
# VK_DYNAMIC_STATE_VERTEX_INPUT_BINDING_STRIDE (Metal requires macOS 14 and an
# Apple4 or Mac2 GPU). Bake the stride into the pipeline on older systems.
# macOS 14 and later keep the dynamic path.
#
# The same macOS DXVK build writes unbound uniform and storage descriptors as
# buffer=VK_NULL_HANDLE and range=VK_WHOLE_SIZE. MoltenVK 1.3 dereferences that
# null buffer. Range 0 is an empty binding and stays safe if a descriptor write
# reaches an unpatched MoltenVK.
if(NOT DEFINED SOURCE_DIR)
	message(FATAL_ERROR "SOURCE_DIR is required")
endif()

set(target "${SOURCE_DIR}/src/dxvk/dxvk_context.cpp")
if(NOT EXISTS "${target}")
	message(FATAL_ERROR "DXVK context source was not found: ${target}")
endif()

file(READ "${target}" content)
set(dxvk_changed FALSE)

set(stride_patch
"    // GeneralsX monterey vertex stride: Metal rejects dynamic binding stride before macOS 14.
    bool newDynamicStrides = true;
#if defined(__APPLE__)
    if (__builtin_available(macOS 14.0, *)) {
      // macOS 14 and later can keep DXVK's dynamic vertex strides.
    } else {
      newDynamicStrides = false;
    }
#endif")

if(content MATCHES "if \\(!__builtin_available\\(macOS 14.0, \\*\\)\\)")
	string(REPLACE
"    // GeneralsX monterey vertex stride: Metal rejects dynamic binding stride before macOS 14.
    bool newDynamicStrides = true;
#if defined(__APPLE__)
    if (!__builtin_available(macOS 14.0, *))
      newDynamicStrides = false;
#endif"
		"${stride_patch}"
		content "${content}")
	set(dxvk_changed TRUE)
	message(STATUS "Patched DXVK to bake vertex strides before macOS 14")
elseif(NOT content MATCHES "GeneralsX monterey vertex stride")
	set(needle "    bool newDynamicStrides = true;")
	string(FIND "${content}" "${needle}" found)
	if(found EQUAL -1)
		message(FATAL_ERROR "DXVK vertex-stride patch point was not found in ${target}")
	endif()

	string(REPLACE "${needle}" "${stride_patch}" content "${content}")
	set(dxvk_changed TRUE)
	message(STATUS "Patched DXVK to bake vertex strides before macOS 14")
endif()

if(NOT content MATCHES "GeneralsX monterey baked stride")
	set(stride_needle "        uint32_t stride = newDynamicStrides ? 0 : strides[i];")
	string(FIND "${content}" "${stride_needle}" stride_found)
	if(stride_found EQUAL -1)
		message(FATAL_ERROR "DXVK baked-stride patch point was not found in ${target}")
	endif()
	string(REPLACE "${stride_needle}"
"        // GeneralsX monterey baked stride: a static pipeline cannot use stride 0.
        uint32_t stride = newDynamicStrides ? 0 : strides[i];
        if (!newDynamicStrides && stride == 0)
          stride = m_state.vi.vertexExtents[i] ? m_state.vi.vertexExtents[i] : 1;"
		content "${content}")
	set(dxvk_changed TRUE)
	message(STATUS "Patched DXVK to bake a non-zero vertex stride")
endif()

if(NOT content MATCHES "GeneralsX monterey null descriptor")
	set(needle "              descriptorInfo.buffer.buffer = VK_NULL_HANDLE;\n              descriptorInfo.buffer.offset = 0;\n              descriptorInfo.buffer.range = VK_WHOLE_SIZE;")
	string(FIND "${content}" "${needle}" found)
	if(found EQUAL -1)
		message(FATAL_ERROR "DXVK null buffer descriptor patch point was not found in ${target}")
	endif()

	string(REPLACE "${needle}"
"              // GeneralsX monterey null descriptor: MoltenVK 1.3 dereferences
              // a null buffer when range is VK_WHOLE_SIZE. An empty binding is size 0.
              descriptorInfo.buffer.buffer = VK_NULL_HANDLE;
              descriptorInfo.buffer.offset = 0;
              descriptorInfo.buffer.range = 0;"
		content "${content}")
	string(REGEX MATCHALL "GeneralsX monterey null descriptor" null_matches "${content}")
	list(LENGTH null_matches null_count)
	if(NOT null_count EQUAL 2)
		message(FATAL_ERROR "DXVK null descriptor patch matched ${null_count} sites, expected 2")
	endif()
	set(dxvk_changed TRUE)
	message(STATUS "Patched DXVK null buffer descriptors to use range 0")
endif()

if(dxvk_changed)
	file(WRITE "${target}" "${content}")
endif()

set(graphics_target "${SOURCE_DIR}/src/dxvk/dxvk_graphics.cpp")
if(NOT EXISTS "${graphics_target}")
	message(FATAL_ERROR "DXVK graphics source was not found: ${graphics_target}")
endif()

file(READ "${graphics_target}" graphics)
set(graphics_changed FALSE)

if(NOT graphics MATCHES "GeneralsX monterey stride feature")
	set(library_needle
"    if (state.viUseDynamicVertexStrides) {
      dyInfo.dynamicStateCount = 1;
      dyInfo.pDynamicStates = &dynamicState;
    }")
	string(FIND "${graphics}" "${library_needle}" library_found)
	if(library_found EQUAL -1)
		message(FATAL_ERROR "DXVK vertex-input library stride state was not found in ${graphics_target}")
	endif()
	string(REPLACE "${library_needle}"
"    // GeneralsX monterey stride feature: do not request a dynamic stride the device rejected.
    bool generalsxDynamicStride = true;
#if defined(__APPLE__)
    if (__builtin_available(macOS 14.0, *)) {
    } else {
      generalsxDynamicStride = false;
    }
#endif
    if (state.viUseDynamicVertexStrides && generalsxDynamicStride) {
      dyInfo.dynamicStateCount = 1;
      dyInfo.pDynamicStates = &dynamicState;
    }"
		graphics "${graphics}")

	set(dynamic_needle
"    if (state.useDynamicVertexStrides())
      dyStates[dyInfo.dynamicStateCount++] = VK_DYNAMIC_STATE_VERTEX_INPUT_BINDING_STRIDE;")
	string(FIND "${graphics}" "${dynamic_needle}" dynamic_found)
	if(dynamic_found EQUAL -1)
		message(FATAL_ERROR "DXVK dynamic stride state was not found in ${graphics_target}")
	endif()
	string(REPLACE "${dynamic_needle}"
"    bool generalsxDynamicStride = true;
#if defined(__APPLE__)
    if (__builtin_available(macOS 14.0, *)) {
    } else {
      generalsxDynamicStride = false;
    }
#endif
    if (state.useDynamicVertexStrides() && generalsxDynamicStride)
      dyStates[dyInfo.dynamicStateCount++] = VK_DYNAMIC_STATE_VERTEX_INPUT_BINDING_STRIDE;"
		graphics "${graphics}")

	string(REGEX MATCHALL "VK_DYNAMIC_STATE_VERTEX_INPUT_BINDING_STRIDE" stride_states "${graphics}")
	list(LENGTH stride_states stride_state_count)
	if(NOT stride_state_count EQUAL 2)
		message(FATAL_ERROR "DXVK graphics source still has ${stride_state_count} stride states, expected 2")
	endif()
	set(graphics_changed TRUE)
	message(STATUS "Patched DXVK to request dynamic vertex strides only when the device supports them")
endif()

if(graphics_changed)
	file(WRITE "${graphics_target}" "${graphics}")
endif()
