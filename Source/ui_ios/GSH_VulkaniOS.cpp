#include <cstdlib>
#include <cassert>
#include "GSH_VulkaniOS.h"
#include "vulkan/Loader.h"
#include "MetalFXUpscaler.h"

CGSH_VulkaniOS::CGSH_VulkaniOS(CAMetalLayer* layer)
    : m_layer(layer)
{
}

CGSHandler::FactoryFunction CGSH_VulkaniOS::GetFactoryFunction(CAMetalLayer* layer)
{
	return [layer]() { return new CGSH_VulkaniOS(layer); };
}

void CGSH_VulkaniOS::InitializeImpl()
{
	//Make sure MoltenVK commits Metal command buffers on vkQueueSubmit's thread, in call order.
	//The MetalFX upscaler relies on this ordering (it commits on the same MTLCommandQueue).
	setenv("MVK_CONFIG_SYNCHRONOUS_QUEUE_SUBMITS", "1", 0);

	m_instance = CreateInstance(true);

	VkIOSSurfaceCreateInfoMVK surfaceCreateInfo = {};
	surfaceCreateInfo.pView = (__bridge void*)m_layer;
	auto result = m_instance.vkCreateIOSSurfaceMVK(m_instance, &surfaceCreateInfo, nullptr, &m_context->surface);
	CHECKVULKANERROR(result);

	m_context->presentUpscaler = MetalFXUpscaler_Create();

	CGSH_Vulkan::InitializeImpl();

	if(!m_context->metalObjectsSupported)
	{
		MetalFXUpscaler_SetStatus(METALFX_STATUS_NO_METAL_OBJECTS);
	}

	{
		CGSize drawableSize = m_layer.drawableSize;

		PRESENTATION_PARAMS presentationParams;
		presentationParams.mode = PRESENTATION_MODE_FIT;
		presentationParams.windowWidth = drawableSize.width;
		presentationParams.windowHeight = drawableSize.height;

		SetPresentationParams(presentationParams);
	}
}

void CGSH_VulkaniOS::PresentBackbuffer()
{
}
