#pragma once

#include "../gs/GSH_Vulkan/GSH_VulkanContext.h"

#define PREFERENCE_VIDEO_METALFX_ENABLED "video.metalfx.enabled"

enum METALFX_STATUS
{
	METALFX_STATUS_IDLE,               //Not used yet (ex.: OpenGL renderer or no frame presented yet)
	METALFX_STATUS_ACTIVE,             //Currently upscaling frames
	METALFX_STATUS_DISABLED,           //Disabled by user
	METALFX_STATUS_UNSUPPORTED_OS,     //iOS < 16
	METALFX_STATUS_UNSUPPORTED_DEVICE, //GPU doesn't support MetalFX spatial scaler
	METALFX_STATUS_NO_METAL_OBJECTS,   //MoltenVK doesn't expose VK_EXT_metal_objects
	METALFX_STATUS_ERROR,              //Something failed while upscaling (bilinear fallback used)
};

METALFX_STATUS MetalFXUpscaler_GetStatus();
void MetalFXUpscaler_SetStatus(METALFX_STATUS);
const char* MetalFXUpscaler_GetStatusString();

GSH_Vulkan::PresentUpscalerPtr MetalFXUpscaler_Create();
