#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/HoLinkHeader.h"

#include <string>
#include <cstring>
#include <filesystem>
#include <new>
#include <iostream>
#include <stdexcept>

int RunOpeningTests()
{
    // The gameplay host runs this case in its empty asset directory. Exercise
    // the real loader, controller and dispatcher without a window or connection.
    if (std::filesystem::exists("StartImage"))
        throw std::runtime_error("Opening failure test requires empty assets");
    smConfig.DebugMode = FALSE;
    {
        HoOpening opening;
        if (opening.Stage || opening.Init() || opening.Draw() || opening.Main())
            throw std::runtime_error("Failed opening load entered initialization, rendering or gameplay");
    }
    InitMaterial();
    {
        // Effect images are the opening group's first materials; the message box keeps its own image.
        char effect[] = "Effect\\ImageData\\Hit1\\Shock01.tga";
        if (CreateTextureMaterial(effect, nullptr, 0, 0, 0, SMMAT_BLEND_ALPHA) != 0 || !InitOpeningMessageBox())
            throw std::runtime_error("The opening message box material was not created");
        for (int part = 0; part < 9; ++part)
        {
            const std::string image = "StartImage\\MessageBox\\NormalBox\\MessageBox" + std::to_string(part) + ".tga";
            const int material = ChatMessage.BoxMaterial(part);
            if (material <= 0 || image != smMaterial[material].smTexture[0]->Name)
                throw std::runtime_error("The opening message box draws another image");
        }
    }
    {
        HoLogin login;
        if (login.ResourcesLoaded)
            throw std::runtime_error("The character select scene loaded before the login started");
    }
    {
        // A login built on reused heap memory starts without a stage: closing it deletes nothing.
        void* storage = ::operator new(sizeof(HoLogin));
        std::memset(storage, 0xcd, sizeof(HoLogin));
        HoLogin* login = new (storage) HoLogin();
        login->~HoLogin();
        ::operator delete(storage);
    }
    const bool initialized = InitOpening() != FALSE;
    const bool dispatched = DrawOpening() != FALSE || MainOpening() != FALSE;
    CloseOpening();
    CloseMaterial();
    if (initialized || dispatched)
        throw std::runtime_error("Opening dispatcher retained a partially loaded scene");
    std::cout << "Opening load failure is propagated before drawing or simulation.\n";
    return 0;
}
