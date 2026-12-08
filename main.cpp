#include "Arena.h"
#include <iostream>
#include <string>

int main(int argc, char* argv[])
{
    std::string config_file = "config.txt";

    // Allow the user to provide a different config file
    if (argc > 1)
    {
        config_file = argv[1];
    }

    Arena game;

    if (!game.start_game(config_file))
    {
        std::cerr << "RobotWarz could not start.\n";
        return 1;
    }

    return 0;
}