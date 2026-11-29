// MetalFX spatial upscaler for the Vulkan (MoltenVK) GS handler.
// Uses VK_EXT_metal_objects to get the MTLTextures backing the Vulkan images.

#define VK_USE_PLATFORM_METAL_EXT
#import <Metal/Metal.h>
#import <MetalFX/MetalFX.h>
#include <atomic>
#include "MetalFXUpscaler.h"
#include "AppConfig.h"

static std::atomic<int> g_metalFxStatus{METALFX_STATUS_IDLE};

METALFX_STATUS MetalFXUpscaler_GetStatus()
{
	return static_cast<METALFX_STATUS>(g_metalFxStatus.load());
}

void MetalFXUpscaler_SetStatus(METALFX_STATUS status)
{
	g_metalFxStatus = status;
}

const char* MetalFXUpscaler_GetStatusString()
{
	switch(MetalFXUpscaler_GetStatus())
	{
	case METALFX_STATUS_ACTIVE:
		return "Active";
	case METALFX_STATUS_DISABLED:
		return "Off";
	case METALFX_STATUS_UNSUPPORTED_OS:
		return "Needs iOS 16";
	case METALFX_STATUS_UNSUPPORTED_DEVICE:
		return "Device not supported";
	case METALFX_STATUS_NO_METAL_OBJECTS:
		return "MoltenVK interop missing";
	case METALFX_STATUS_ERROR:
		return "Error (bilinear fallback)";
	case METALFX_STATUS_IDLE:
	default:
		return "Vulkan renderer only";
	}
}

class CMetalFXUpscaler : public GSH_Vulkan::IPresentUpscaler
{
public:
	bool IsEnabled() override
	{
		bool enabled = CAppConfig::GetInstance().GetPreferenceBoolean(PREFERENCE_VIDEO_METALFX_ENABLED);
		if(!enabled)
		{
			MetalFXUpscaler_SetStatus(METALFX_STATUS_DISABLED);
			return false;
		}
		if(m_permanentlyFailed)
		{
			return false;
		}
		return true;
	}

	bool Upscale(VkDevice device, VkQueue queue, PFN_vkGetDeviceProcAddr getDeviceProcAddr,
	             VkImage inputImage, VkFormat, uint32 inputWidth, uint32 inputHeight,
	             VkImage outputImage, VkFormat, uint32 outputWidth, uint32 outputHeight) override
	{
		if(@available(iOS 16.0, *))
		{
			@autoreleasepool
			{
				return UpscaleImpl(device, queue, getDeviceProcAddr, inputImage, inputWidth, inputHeight, outputImage, outputWidth, outputHeight);
			}
		}
		else
		{
			MetalFXUpscaler_SetStatus(METALFX_STATUS_UNSUPPORTED_OS);
			m_permanentlyFailed = true;
			return false;
		}
	}

private:
	id<MTLTexture> GetTexture(VkDevice device, VkImage image)
	{
		VkExportMetalTextureInfoEXT textureInfo = {};
		textureInfo.sType = VK_STRUCTURE_TYPE_EXPORT_METAL_TEXTURE_INFO_EXT;
		textureInfo.image = image;
		textureInfo.plane = VK_IMAGE_ASPECT_PLANE_0_BIT;

		VkExportMetalObjectsInfoEXT objectsInfo = {};
		objectsInfo.sType = VK_STRUCTURE_TYPE_EXPORT_METAL_OBJECTS_INFO_EXT;
		objectsInfo.pNext = &textureInfo;

		m_vkExportMetalObjectsEXT(device, &objectsInfo);
		return textureInfo.mtlTexture;
	}

	API_AVAILABLE(ios(16.0))
	bool UpscaleImpl(VkDevice device, VkQueue queue, PFN_vkGetDeviceProcAddr getDeviceProcAddr,
	                 VkImage inputImage, uint32 inputWidth, uint32 inputHeight,
	                 VkImage outputImage, uint32 outputWidth, uint32 outputHeight)
	{
		if(!m_vkExportMetalObjectsEXT)
		{
			m_vkExportMetalObjectsEXT = reinterpret_cast<PFN_vkExportMetalObjectsEXT>(getDeviceProcAddr(device, "vkExportMetalObjectsEXT"));
			if(!m_vkExportMetalObjectsEXT)
			{
				MetalFXUpscaler_SetStatus(METALFX_STATUS_NO_METAL_OBJECTS);
				m_permanentlyFailed = true;
				return false;
			}
		}

		id<MTLTexture> inputTexture = GetTexture(device, inputImage);
		id<MTLTexture> outputTexture = GetTexture(device, outputImage);
		if(!inputTexture || !outputTexture)
		{
			NSLog(@"MetalFX: Failed to get Metal textures from Vulkan images.");
			MetalFXUpscaler_SetStatus(METALFX_STATUS_ERROR);
			return false;
		}

		id<MTLDevice> mtlDevice = inputTexture.device;

		if(m_device != mtlDevice)
		{
			m_device = mtlDevice;
			m_scalerObject = nil;
		}

		//Use the same MTLCommandQueue as MoltenVK's VkQueue: Metal executes command buffers of a
		//queue in commit order and tracks texture hazards between them, so no CPU wait is needed.
		if(m_vkQueue != queue || m_commandQueue == nil)
		{
			VkExportMetalCommandQueueInfoEXT queueInfo = {};
			queueInfo.sType = VK_STRUCTURE_TYPE_EXPORT_METAL_COMMAND_QUEUE_INFO_EXT;
			queueInfo.queue = queue;

			VkExportMetalObjectsInfoEXT objectsInfo = {};
			objectsInfo.sType = VK_STRUCTURE_TYPE_EXPORT_METAL_OBJECTS_INFO_EXT;
			objectsInfo.pNext = &queueInfo;

			m_vkExportMetalObjectsEXT(device, &objectsInfo);
			m_commandQueue = queueInfo.mtlCommandQueue;
			m_vkQueue = queue;
			if(m_commandQueue == nil)
			{
				NSLog(@"MetalFX: Failed to get Metal command queue from Vulkan queue.");
				MetalFXUpscaler_SetStatus(METALFX_STATUS_ERROR);
				m_permanentlyFailed = true;
				return false;
			}
		}

		id<MTLFXSpatialScaler> m_scaler = m_scalerObject;

		if(![MTLFXSpatialScalerDescriptor supportsDevice:mtlDevice])
		{
			MetalFXUpscaler_SetStatus(METALFX_STATUS_UNSUPPORTED_DEVICE);
			m_permanentlyFailed = true;
			return false;
		}

		bool needsNewScaler = (m_scaler == nil) ||
		                      (m_scalerInputWidth != inputWidth) || (m_scalerInputHeight != inputHeight) ||
		                      (m_scalerOutputWidth != outputWidth) || (m_scalerOutputHeight != outputHeight) ||
		                      (m_scalerInputFormat != inputTexture.pixelFormat) || (m_scalerOutputFormat != outputTexture.pixelFormat);

		if(needsNewScaler)
		{
			m_scaler = nil;
			m_scalerObject = nil;

			MTLFXSpatialScalerDescriptor* desc = [[MTLFXSpatialScalerDescriptor alloc] init];
			desc.inputWidth = inputWidth;
			desc.inputHeight = inputHeight;
			desc.outputWidth = outputWidth;
			desc.outputHeight = outputHeight;
			desc.colorTextureFormat = inputTexture.pixelFormat;
			desc.outputTextureFormat = outputTexture.pixelFormat;
			desc.colorProcessingMode = MTLFXSpatialScalerColorProcessingModePerceptual;

			m_scaler = [desc newSpatialScalerWithDevice:mtlDevice];
			m_scalerObject = m_scaler;
			if(m_scaler == nil)
			{
				NSLog(@"MetalFX: Failed to create spatial scaler (%dx%d -> %dx%d).", inputWidth, inputHeight, outputWidth, outputHeight);
				MetalFXUpscaler_SetStatus(METALFX_STATUS_ERROR);
				return false;
			}

			if((inputTexture.usage & m_scaler.colorTextureUsage) != m_scaler.colorTextureUsage)
			{
				NSLog(@"MetalFX: Input texture usage not compatible (have 0x%lx, need 0x%lx).",
				      (unsigned long)inputTexture.usage, (unsigned long)m_scaler.colorTextureUsage);
			}
			if((outputTexture.usage & m_scaler.outputTextureUsage) != m_scaler.outputTextureUsage)
			{
				NSLog(@"MetalFX: Output texture usage not compatible (have 0x%lx, need 0x%lx).",
				      (unsigned long)outputTexture.usage, (unsigned long)m_scaler.outputTextureUsage);
				MetalFXUpscaler_SetStatus(METALFX_STATUS_ERROR);
				m_scaler = nil;
				m_scalerObject = nil;
				return false;
			}

			m_scalerInputWidth = inputWidth;
			m_scalerInputHeight = inputHeight;
			m_scalerOutputWidth = outputWidth;
			m_scalerOutputHeight = outputHeight;
			m_scalerInputFormat = inputTexture.pixelFormat;
			m_scalerOutputFormat = outputTexture.pixelFormat;
		}

		m_scaler.colorTexture = inputTexture;
		m_scaler.outputTexture = outputTexture;
		m_scaler.inputContentWidth = inputWidth;
		m_scaler.inputContentHeight = inputHeight;

		id<MTLCommandBuffer> commandBuffer = [m_commandQueue commandBuffer];
		commandBuffer.label = @"Play! MetalFX";
		[m_scaler encodeToCommandBuffer:commandBuffer];
		[commandBuffer addCompletedHandler:^(id<MTLCommandBuffer> completedBuffer) {
		  if(completedBuffer.status == MTLCommandBufferStatusError)
		  {
			  NSLog(@"MetalFX: Command buffer failed: %@", completedBuffer.error);
			  MetalFXUpscaler_SetStatus(METALFX_STATUS_ERROR);
		  }
		}];
		[commandBuffer commit];

		if(MetalFXUpscaler_GetStatus() != METALFX_STATUS_ERROR)
		{
			MetalFXUpscaler_SetStatus(METALFX_STATUS_ACTIVE);
		}
		return true;
	}

	PFN_vkExportMetalObjectsEXT m_vkExportMetalObjectsEXT = nullptr;
	bool m_permanentlyFailed = false;

	id<MTLDevice> m_device = nil;
	id<MTLCommandQueue> m_commandQueue = nil;
	VkQueue m_vkQueue = VK_NULL_HANDLE;
	id m_scalerObject = nil; //id<MTLFXSpatialScaler>, kept untyped to avoid availability issues on iOS < 16
	uint32 m_scalerInputWidth = 0;
	uint32 m_scalerInputHeight = 0;
	uint32 m_scalerOutputWidth = 0;
	uint32 m_scalerOutputHeight = 0;
	MTLPixelFormat m_scalerInputFormat = MTLPixelFormatInvalid;
	MTLPixelFormat m_scalerOutputFormat = MTLPixelFormatInvalid;
};

GSH_Vulkan::PresentUpscalerPtr MetalFXUpscaler_Create()
{
	CAppConfig::GetInstance().RegisterPreferenceBoolean(PREFERENCE_VIDEO_METALFX_ENABLED, true);
	return std::make_shared<CMetalFXUpscaler>();
}
