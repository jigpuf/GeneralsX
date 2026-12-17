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

if(NOT content MATCHES "GeneralsX monterey vertex stride")
	set(needle "    bool newDynamicStrides = true;")
	string(FIND "${content}" "${needle}" found)
	if(found EQUAL -1)
		message(FATAL_ERROR "DXVK vertex-stride patch point was not found in ${target}")
	endif()

	string(REPLACE "${needle}"
"    // GeneralsX monterey vertex stride: Metal rejects dynamic binding stride before macOS 14.
    bool newDynamicStrides = true;
#if defined(__APPLE__)
    if (!__builtin_available(macOS 14.0, *))
      newDynamicStrides = false;
#endif"
		content "${content}")
	set(dxvk_changed TRUE)
	message(STATUS "Patched DXVK to bake vertex strides before macOS 14")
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
