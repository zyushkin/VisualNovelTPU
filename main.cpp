#include <exception>
#include <filesystem>
#include <iostream>

#include "game.h"

// Игра читает файлы по относительным путям, поэтому сначала переходим в папку,
// где лежит dialogue.json: это может быть текущая папка, папка программы
// или одна из папок выше (если запускаем из build/)
static bool enterGameFolder(const char* programPath)
{
    namespace fs = std::filesystem;
    std::error_code error;

    for (fs::path dir : {fs::current_path(error), fs::absolute(programPath, error).parent_path()})
    {
        for (int level = 0; level < 4 && !dir.empty(); ++level)
        {
            if (fs::exists(dir / "dialogue.json", error))
            {
                fs::current_path(dir, error);
                return !error;
            }
            dir = dir.parent_path();
        }
    }
    return false;
}

int main(int argc, char* argv[])
{
    if (!enterGameFolder(argc > 0 ? argv[0] : "."))
    {
        std::cerr << "Не найдены файлы игры (dialogue.json и папка assets)" << std::endl;
        return 1;
    }

    try
    {
        Game game;
        game.run();
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << std::endl;
        return 1;
    }

    return 0;
}
