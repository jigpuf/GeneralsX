#!/usr/bin/env python3
# GeneralsX @bugfix Cursor 17/12/2026
# MoltenVK 1.3 treats VK_WHOLE_SIZE as "ask the buffer object for its size".
# DXVK writes unbound uniform and storage descriptors as buffer=VK_NULL_HANDLE
# and range=VK_WHOLE_SIZE (VK_EXT_robustness2 nullDescriptor). MVKBufferDescriptor::write
# then calls getBufferSize(), which dereferences the null buffer. Sibling push,
# write, and bind paths in this file have the same shape for images, texel buffers,
# and samplers. MVKDescriptorSet.mm only stores the descriptor and does not
# recompute VK_WHOLE_SIZE.

import sys
from pathlib import Path


def replace_n(text, old, new, label, count):
    found = text.count(old)
    if found == 0 and text.count(new) >= count:
        print(f"{label}: already patched")
        return text
    if found != count:
        raise SystemExit(f"{label}: expected {count} occurrence(s), found {found}")
    print(f"{label}: patched {found}")
    return text.replace(old, new)


def patch_descriptor(text):
    text = replace_n(
        text,
        """uint32_t MVKBufferDescriptor::getBufferSize(VkDeviceSize dynamicOffset) {
	return uint32_t((_buffRange == VK_WHOLE_SIZE
					 ? _mvkBuffer->getByteCount() - (_mvkBuffer->getMTLBufferOffset() + _buffOffset + dynamicOffset)
					 : _buffRange));
}""",
        """uint32_t MVKBufferDescriptor::getBufferSize(VkDeviceSize dynamicOffset) {
	// GeneralsX null descriptor: VK_WHOLE_SIZE with a null buffer is an empty binding.
	if (!_mvkBuffer) { return 0; }
	return uint32_t((_buffRange == VK_WHOLE_SIZE
					 ? _mvkBuffer->getByteCount() - (_mvkBuffer->getMTLBufferOffset() + _buffOffset + dynamicOffset)
					 : _buffRange));
}""",
        "getBufferSize",
        1,
    )
    text = replace_n(
        text,
        "mvkDescSet->setBufferSize(argIdx, getBufferSize());",
        "mvkDescSet->setBufferSize(argIdx, _mvkBuffer ? getBufferSize() : 0);",
        "buffer write size",
        1,
    )
    text = replace_n(
        text,
        """MVKBuffer* buffer = (MVKBuffer*)bufferInfo.buffer;
                bb.mtlBuffer = buffer->getMTLBuffer();
                bb.offset = buffer->getMTLBufferOffset() + bufferInfo.offset;
                if (bufferInfo.range == VK_WHOLE_SIZE)
                    bb.size = (uint32_t)(buffer->getByteCount() - bb.offset);
                else
                    bb.size = (uint32_t)bufferInfo.range;""",
        """MVKBuffer* buffer = (MVKBuffer*)bufferInfo.buffer;
                if (buffer) {
                    bb.mtlBuffer = buffer->getMTLBuffer();
                    bb.offset = buffer->getMTLBufferOffset() + bufferInfo.offset;
                    if (bufferInfo.range == VK_WHOLE_SIZE)
                        bb.size = (uint32_t)(buffer->getByteCount() - bb.offset);
                    else
                        bb.size = (uint32_t)bufferInfo.range;
                } else {
                    bb.mtlBuffer = nil;
                    bb.offset = 0;
                    bb.size = 0;
                }""",
        "push buffer",
        1,
    )
    text = replace_n(
        text,
        "tb.mtlTexture = imageView->getMTLTexture(planeIndex);",
        "tb.mtlTexture = imageView ? imageView->getMTLTexture(planeIndex) : nil;",
        "push image view",
        2,
    )
    text = replace_n(
        text,
        "tb.swizzle = (_info.descriptorType == VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE) ? imageView->getPackedSwizzle() : 0;",
        "tb.swizzle = (imageView && _info.descriptorType == VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE) ? imageView->getPackedSwizzle() : 0;",
        "push image swizzle",
        1,
    )
    text = replace_n(
        text,
        "tb.mtlTexture = bufferView->getMTLTexture();",
        "tb.mtlTexture = bufferView ? bufferView->getMTLTexture() : nil;",
        "push texel buffer",
        1,
    )
    text = replace_n(
        text,
        "sb.mtlSamplerState = sampler->getMTLSamplerState();",
        "sb.mtlSamplerState = sampler ? sampler->getMTLSamplerState() : nil;",
        "push sampler",
        2,
    )
    text = replace_n(
        text,
        "if (descType == VK_DESCRIPTOR_TYPE_STORAGE_IMAGE && !mvkDSLBind->getMetalFeatures().nativeTextureAtomics) {",
        "if (mtlTexture && descType == VK_DESCRIPTOR_TYPE_STORAGE_IMAGE && !mvkDSLBind->getMetalFeatures().nativeTextureAtomics) {",
        "image write/encode storage",
        2,
    )
    text = replace_n(
        text,
        "if (descType == VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER && !mvkDSLBind->getMetalFeatures().nativeTextureAtomics) {",
        "if (mtlTexture && descType == VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER && !mvkDSLBind->getMetalFeatures().nativeTextureAtomics) {",
        "texel write/encode storage",
        2,
    )
    text = replace_n(
        text,
        "if (descType == VK_DESCRIPTOR_TYPE_STORAGE_IMAGE && !cmdEncoder->getMetalFeatures().nativeTextureAtomics) {",
        "if (tb.mtlTexture && descType == VK_DESCRIPTOR_TYPE_STORAGE_IMAGE && !cmdEncoder->getMetalFeatures().nativeTextureAtomics) {",
        "image bind storage",
        1,
    )
    text = replace_n(
        text,
        "if (descType == VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER && !cmdEncoder->getMetalFeatures().nativeTextureAtomics) {",
        "if (tb.mtlTexture && descType == VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER && !cmdEncoder->getMetalFeatures().nativeTextureAtomics) {",
        "texel bind storage",
        1,
    )
    text = replace_n(
        text,
        "if (_info.descriptorType == VK_DESCRIPTOR_TYPE_STORAGE_IMAGE) {",
        "if (tb.mtlTexture && _info.descriptorType == VK_DESCRIPTOR_TYPE_STORAGE_IMAGE) {",
        "push image storage size",
        1,
    )
    text = replace_n(
        text,
        "if (_info.descriptorType == VK_DESCRIPTOR_TYPE_STORAGE_IMAGE && !getMetalFeatures().nativeTextureAtomics) {",
        "if (tb.mtlTexture && _info.descriptorType == VK_DESCRIPTOR_TYPE_STORAGE_IMAGE && !getMetalFeatures().nativeTextureAtomics) {",
        "push image storage bind",
        1,
    )
    text = replace_n(
        text,
        "if (_info.descriptorType == VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER) {",
        "if (tb.mtlTexture && _info.descriptorType == VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER) {",
        "push texel storage size",
        1,
    )
    text = replace_n(
        text,
        "if (_info.descriptorType == VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER && !getMetalFeatures().nativeTextureAtomics) {",
        "if (tb.mtlTexture && _info.descriptorType == VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER && !getMetalFeatures().nativeTextureAtomics) {",
        "push texel storage bind",
        1,
    )
    if "GeneralsX null descriptor" not in text:
        raise SystemExit("null descriptor guard was not inserted")
    return text


def main():
    if len(sys.argv) != 2:
        raise SystemExit(f"usage: {sys.argv[0]} <MoltenVK source root>")
    root = Path(sys.argv[1])
    path = root / "MoltenVK/MoltenVK/GPUObjects/MVKDescriptor.mm"
    if not path.is_file():
        raise SystemExit(f"MVKDescriptor.mm was not found under {root}")
    original = path.read_text()
    patched = patch_descriptor(original)
    if patched != original:
        path.write_text(patched)
    set_path = root / "MoltenVK/MoltenVK/GPUObjects/MVKDescriptorSet.mm"
    if set_path.is_file() and "VK_WHOLE_SIZE" in set_path.read_text():
        raise SystemExit("MVKDescriptorSet.mm gained a VK_WHOLE_SIZE path; audit it before shipping")
    print(f"MoltenVK null descriptor patch applied to {path}")


if __name__ == "__main__":
    main()
