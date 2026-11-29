#pragma once

#include "vulkan/VulkanDef.h"
#include "vulkan/StructDefs.h"
#include "vulkan/Annotations.h"
#include "vulkan/Device.h"
#include "vulkan/Buffer.h"
#include "vulkan/CommandBufferPool.h"
#include "../GSHandler.h"

#ifdef _DEBUG
#define GSH_VULKAN_USE_ANNOTATIONS 1
#else
#define GSH_VULKAN_USE_ANNOTATIONS 0
#endif

namespace GSH_Vulkan
{
	//Optional hook used to upscale the final presented frame with a platform specific
	//upscaler (ex.: MetalFX on Apple platforms). Upscale is called after the input image
	//rendering has been submitted to the queue. The upscaler must submit its work on the
	//same queue (in order) so that no CPU synchronization is needed. Both images are in
	//VK_IMAGE_LAYOUT_GENERAL.
	class IPresentUpscaler
	{
	public:
		virtual ~IPresentUpscaler() = default;

		//Returns true if the upscaler should be used for the current frame
		virtual bool IsEnabled() = 0;

		//Format the output image must use
		virtual VkFormat GetOutputFormat() const
		{
			return VK_FORMAT_R8G8B8A8_UNORM;
		}

		//Returns false if upscaling failed (caller will fallback to bilinear scaling)
		virtual bool Upscale(VkDevice, VkQueue, PFN_vkGetDeviceProcAddr,
		                     VkImage inputImage, VkFormat inputFormat, uint32 inputWidth, uint32 inputHeight,
		                     VkImage outputImage, VkFormat outputFormat, uint32 outputWidth, uint32 outputHeight) = 0;
	};
	typedef std::shared_ptr<IPresentUpscaler> PresentUpscalerPtr;

	class CContext
	{
	public:
		Framework::Vulkan::CInstance* instance = nullptr;
		VkPhysicalDevice physicalDevice;
		Framework::Vulkan::CDevice device;
		Framework::Vulkan::CAnnotations<GSH_VULKAN_USE_ANNOTATIONS> annotations;
		VkSurfaceKHR surface = VK_NULL_HANDLE;
		VkSurfaceFormatKHR surfaceFormat = {VK_FORMAT_UNDEFINED, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR};
		PresentUpscalerPtr presentUpscaler;
		bool metalObjectsSupported = false;
		VkDeviceSize storageBufferAlignment = 0;
		uint32 computeWorkgroupInvocations = 0;
		Framework::Vulkan::CCommandBufferPool commandBufferPool;
		VkQueue queue = VK_NULL_HANDLE;
		VkDescriptorPool descriptorPool = VK_NULL_HANDLE;
		VkPhysicalDeviceMemoryProperties physicalDeviceMemoryProperties;
		Framework::Vulkan::CBuffer memoryBuffer;
		Framework::Vulkan::CBuffer memoryBufferCopy;
		Framework::Vulkan::CBuffer memoryBufferTransfer;
		Framework::Vulkan::CBuffer clutBuffer;
		VkImageView swizzleTablePSMCT32View = VK_NULL_HANDLE;
		VkImageView swizzleTablePSMCT16View = VK_NULL_HANDLE;
		VkImageView swizzleTablePSMCT16SView = VK_NULL_HANDLE;
		VkImageView swizzleTablePSMT8View = VK_NULL_HANDLE;
		VkImageView swizzleTablePSMT4View = VK_NULL_HANDLE;
		VkImageView swizzleTablePSMZ32View = VK_NULL_HANDLE;
		VkImageView swizzleTablePSMZ16View = VK_NULL_HANDLE;
		VkImageView swizzleTablePSMZ16SView = VK_NULL_HANDLE;

		VkImageView GetSwizzleTable(uint32 psm) const
		{
			switch(psm)
			{
			default:
				assert(false);
				[[fallthrough]];
			case CGSHandler::PSMCT32:
			case CGSHandler::PSMCT24:
			case CGSHandler::PSMCT24_UNK:
			case CGSHandler::PSMT8H:
			case CGSHandler::PSMT4HL:
			case CGSHandler::PSMT4HH:
				return swizzleTablePSMCT32View;
			case CGSHandler::PSMCT16:
				return swizzleTablePSMCT16View;
			case CGSHandler::PSMCT16S:
				return swizzleTablePSMCT16SView;
			case CGSHandler::PSMT8:
				return swizzleTablePSMT8View;
			case CGSHandler::PSMT4:
				return swizzleTablePSMT4View;
			case CGSHandler::PSMZ32:
			case CGSHandler::PSMZ24:
				return swizzleTablePSMZ32View;
			case CGSHandler::PSMZ16:
				return swizzleTablePSMZ16View;
			case CGSHandler::PSMZ16S:
				return swizzleTablePSMZ16SView;
			}
		}
	};

	typedef std::shared_ptr<CContext> ContextPtr;
}
