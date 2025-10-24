/***************************************************************************
 # Copyright (c) 2015-23, NVIDIA CORPORATION. All rights reserved.
 #
 # Redistribution and use in source and binary forms, with or without
 # modification, are permitted provided that the following conditions
 # are met:
 #  * Redistributions of source code must retain the above copyright
 #    notice, this list of conditions and the following disclaimer.
 #  * Redistributions in binary form must reproduce the above copyright
 #    notice, this list of conditions and the following disclaimer in the
 #    documentation and/or other materials provided with the distribution.
 #  * Neither the name of NVIDIA CORPORATION nor the names of its
 #    contributors may be used to endorse or promote products derived
 #    from this software without specific prior written permission.
 #
 # THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS "AS IS" AND ANY
 # EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 # IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 # PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL THE COPYRIGHT OWNER OR
 # CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 # EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 # PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 # PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 # OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 # (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 # OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 **************************************************************************/
#include "test1.h"

#include "Core/Pass/RasterPass.h"

FALCOR_EXPORT_D3D12_AGILITY_SDK
static const std::string kDefaultScene = "Arcade/Arcade.pyscene";

uint32_t mSampleGuiWidth = 250;
uint32_t mSampleGuiHeight = 200;
uint32_t mSampleGuiPositionX = 20;
uint32_t mSampleGuiPositionY = 40;

test1::test1(const SampleAppConfig& config) : SampleApp(config)
{
    //
}

test1::~test1()
{
    //
}

void test1::onLoad(RenderContext* pRenderContext)
{
    // load scene
    mpScene = Scene::create(getDevice(), kDefaultScene);
    mpCamera = mpScene->getCamera();

    // Update the controllers
    float radius = mpScene->getSceneBounds().radius();
    mpScene->setCameraSpeed(radius * 0.25f);
    float nearZ = std::max(0.1f, radius / 750.0f);
    float farZ = radius * 10;
    mpCamera->setDepthRange(nearZ, farZ);
    mpCamera->setAspectRatio(1.0f);

    // Get shader modules and type conformances for types used by the scene.
    // These need to be set on the program in order to use Falcor's material system.
    auto shaderModules = mpScene->getShaderModules();
    auto typeConformances = mpScene->getTypeConformances();

    // Get scene defines. These need to be set on any program using the scene.
    auto defines = mpScene->getSceneDefines();

    // Create raster pass.
    // This utility wraps the creation of the program and vars, and sets the necessary scene defines.
    ProgramDesc rasterProgDesc;
    rasterProgDesc.addShaderModules(shaderModules);
    rasterProgDesc.addShaderLibrary("Samples/test1/test1.3d.slang").vsEntry("vsMain").psEntry("psMain");
    rasterProgDesc.addTypeConformances(typeConformances);

    mpRasterPass = RasterPass::create(getDevice(), rasterProgDesc, defines);

    // create rasterizer state
    RasterizerState::Desc rsDesc;
    mpNoCullRastState = RasterizerState::create(rsDesc);

    // Depth test
    DepthStencilState::Desc dsDesc;
    dsDesc.setDepthEnabled(false);
    mpNoDepthDS = DepthStencilState::create(dsDesc);

    // Blend state
    BlendState::Desc blendDesc;
    mpOpaqueBS = BlendState::create(blendDesc);

    // stored factor
    mpStoredFactor = getDevice()->createTexture2D(1024, 1024, ResourceFormat::RGBA32Float, 1, 1,
        nullptr, ResourceBindFlags::UnorderedAccess | ResourceBindFlags::ShaderResource);
    mpResult = getDevice()->createTexture2D(1024, 1024, ResourceFormat::RGBA32Float, 1, 1,
        nullptr, ResourceBindFlags::UnorderedAccess | ResourceBindFlags::ShaderResource);

    // Jeep texture
    std::filesystem::path refPath = getRuntimeDirectory() / fmt::format("data/tests/jeep.jpg", "jeep.jpg");
    std::cout << refPath << std::endl;
    assert(std::filesystem::exists(refPath));

    mpJeepTexture = Texture::createFromFile(getDevice(), refPath, true, false);
    Sampler::Desc samplerDesc;
    mpTextureSampler = getDevice()->createSampler(samplerDesc);

    // print current Directory
    std::cout << "Current Directory: " << std::filesystem::current_path() << std::endl;

    // Load shaders
    mpMainPass = ComputePass::create(getDevice(), "Samples/test1/test1.slang", "main");
}

void test1::onShutdown()
{
    //
}

void test1::onResize(uint32_t width, uint32_t height)
{
    //
    assert(width == 1024 && height == 1024);
}

void test1::onFrameRender(RenderContext* pRenderContext, const ref<Fbo>& pTargetFbo)
{
    const float4 clearColor(0.38f, 0.52f, 0.10f, 1);
    pRenderContext->clearFbo(pTargetFbo.get(), clearColor, 1.0f, 0, FboAttachmentType::All);

    // Bind pTargetFbo's color texture as UAV in mpMainPass
    if (pTargetFbo && pTargetFbo->getColorTexture(0))
    {
        auto var = mpMainPass->getRootVar()["TestCB"];
        var["iResolution"] = int2(1024, 1024);
        var["jeep_texture"] = mpJeepTexture;
        var["samplerState"] = mpTextureSampler;
        var["outputTexture"] = mpResult;
        var["stored_factor"] = mpStoredFactor;
        var["gradient_speed"] = mGradientSpeed;
    }

    if (mpScene && mRenderScene)
    {
        IScene::UpdateFlags updates = mpScene->update(pRenderContext, getGlobalClock().getTime());
        if (is_set(updates, IScene::UpdateFlags::GeometryChanged))
            FALCOR_THROW("This sample does not support scene geometry changes.");
        if (is_set(updates, IScene::UpdateFlags::RecompileNeeded))
            FALCOR_THROW("This sample does not support scene changes that require shader recompilation.");

        mpRasterPass->getState()->setFbo(pTargetFbo);
        mpScene->rasterize(pRenderContext, mpRasterPass->getState().get(), mpRasterPass->getVars().get());
    }
    else
    {
        // run final pass
        mpMainPass->execute(pRenderContext, 1024, 1024, 1);

        // Copy result to screen
        pRenderContext->blit(mpResult->getSRV(), pTargetFbo->getColorTexture(0)->getRTV());
    }
}

void test1::onGuiRender(Gui* pGui)
{
    Gui::Window w(pGui, "Falcor", {250, 200});
    renderGlobalUI(pGui);
    w.text("Hello from test1");
    w.checkbox("Render Scene", mRenderScene);
    if (w.button("Reset Jeep Factor"))
    {
        mpStoredFactor = getDevice()->createTexture2D(1024, 1024, ResourceFormat::RGBA32Float, 1, 1,
            nullptr, ResourceBindFlags::UnorderedAccess | ResourceBindFlags::ShaderResource);
    }
    w.var("Gradient Speed", mGradientSpeed, 0.0f, 5.0f);

    mpScene->renderUI(w);
}

bool test1::onKeyEvent(const KeyboardEvent& keyEvent)
{
    return mpScene && mpScene->onKeyEvent(keyEvent);
}

bool test1::onMouseEvent(const MouseEvent& mouseEvent)
{
    return mpScene && mpScene->onMouseEvent(mouseEvent);
}

void test1::onHotReload(HotReloadFlags reloaded)
{
    //
}

int runMain(int argc, char** argv)
{
    SampleAppConfig config;
    config.windowDesc.width = 1024;
    config.windowDesc.height = 1024;
    config.windowDesc.resizableWindow = false;
    config.windowDesc.title = "Falcor Project Template";
    config.windowDesc.resizableWindow = true;

    test1 project(config);
    return project.run();
}

int main(int argc, char** argv)
{
    return catchAndReportAllExceptions([&]() { return runMain(argc, argv); });
}
