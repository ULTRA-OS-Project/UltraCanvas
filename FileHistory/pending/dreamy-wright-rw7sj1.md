## Apps/UltraAIApp/UltraAIDashboard.cpp
Image Generation opens a window of its own

## Apps/UltraAIApp/UltraAIDialogs.cpp
Image Generation has a window of its own (UltraAIImageDialog); ApplyCredential is shared with it

## Apps/UltraAIApp/UltraAIDialogs.h
Image Generation has a window of its own; ApplyCredential

## Apps/UltraAIApp/UltraAILocalModelText.cpp
picture models

## Apps/UltraAIApp/UltraAILocalModelsPage.cpp
picture models; what of a model is here already

## Apps/UltraAIApp/main.cpp
--images opens the Image Generation window at start

## UltraAI/adapters/local/include/UltraAILocal.h
pictures on sd-server

## UltraAI/adapters/local/src/LocalAdapters.cpp
pictures on sd-server

## UltraAI/include/UltraAIImageGen.h
ImageJobEvent::step, totalSteps

## UltraAI/runtime/include/UltraAILocalRuntime.h
picture models (sd-server): LocalModelFile::role, a file two models share is downloaded once (LocalModelInfo::sharedBytes)

## UltraAI/runtime/src/LocalRuntime.cpp
sd-server; a file another installed model has is linked, not downloaded again

## UltraAI/runtime/src/LocalRuntimeBuiltinData.cpp
sd-server and FLUX.2 klein 4B: making pictures

## UltraAI/runtime/src/LocalRuntimeCatalogue.cpp
a file's role

## UltraAI/runtime/src/LocalRuntimeHardware.cpp
sd-server's command line

## UltraAI/runtime/src/LocalRuntimeInternal.h
sd-server's command line; IsPartFile, EngineHealthPath

## UltraAI/runtime/src/LocalRuntimeSources.cpp
picture models of our own catalogue format (sd-server)

## UltraAI/runtime/src/LocalRuntimeStorage.cpp
a file two models share is counted once

## UltraAI/src/CapabilityFactories.cpp
pictures: the local provider and stable-diffusion-cpp

## UltraAI/src/Routing.cpp
"local" first for imagegen too (sd-server)

## UltraAI/ui/src/LocalModelDialog.cpp
a picture model's title; what of a model is here already; the buttons are no longer cut off at the bottom, nor a failure's reason

## UltraAI/runtime/src/LocalRuntime.cpp
a download that breaks off goes on by itself, three times at most

## Apps/UltraAIApp/UltraAISettingsWindow.cpp
picture models in a model's line
