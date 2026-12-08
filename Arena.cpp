#include <thread>
#include <chrono>
#include <filesystem>
#include <cctype>
#include "Arena.h"

#include <iostream>
#include <fstream>
#include <sstream>
#include <cstdlib>
#include <ctime>
#include <algorithm>

// Constructor
Arena::Arena()
{
    rows = 20;
    cols = 20;
    max_rounds = 10000;
    sleep_interval = 0.5;
    game_live = true;

    flamethrower_count = 5;
    pit_count = 5;
    mound_count = 5;

    std::srand(static_cast<unsigned int>(std::time(nullptr)));

    std::cout << "RobotWarz Arena created!\n";
}

// Destructor
Arena::~Arena()
{
    // Clean up loaded robots and shared libraries
    for (auto& info : robots)
    {
        delete info.robot;

        if (info.library_handle != nullptr)
        {
            dlclose(info.library_handle);
        }
    }
}

// Load settings from config.txt
bool Arena::load_config(const std::string& filename)
{
    std::ifstream file(filename);

    if (!file.is_open())
    {
        std::cerr << "Could not open config file: "
                  << filename << '\n';
        return false;
    }

    std::string line;

    while (std::getline(file, line))
    {
        std::stringstream ss(line);
        std::string setting;

        std::getline(ss, setting, ':');

        if (setting == "Arena_Size")
        {
            ss >> rows >> cols;
        }
        else if (setting == "Max_Rounds")
        {
            ss >> max_rounds;
        }
        else if (setting == "Sleep_interval")
        {
            ss >> sleep_interval;
        }
        else if (setting == "Game_State_Live")
        {
            std::string value;
            ss >> value;
            game_live = (value == "true");
        }
        else if (setting == "Flamethrowers")
        {
            ss >> flamethrower_count;
        }
        else if (setting == "Pits")
        {
            ss >> pit_count;
        }
        else if (setting == "Mounds")
        {
            ss >> mound_count;
        }
    }

    file.close();

    if (rows <= 0 || cols <= 0 || max_rounds <= 0 ||
        flamethrower_count < 0 || pit_count < 0 ||
        mound_count < 0)
    {
        std::cerr << "Invalid configuration settings.\n";
        return false;
    }

    std::cout << "Arena boundaries: "
              << rows << " x " << cols << '\n';

    return true;
}

// Create an empty board
void Arena::create_board()
{
    board.clear();

    board.resize(rows, std::vector<char>(cols, '.'));

    std::cout << "Created arena: "
              << rows << " rows and "
              << cols << " columns.\n";
}

// Check whether a location is inside the board
bool Arena::is_inside_board(int row, int col)
{
    return row >= 0 && row < rows &&
           col >= 0 && col < cols;
}

// Check whether a cell is empty
bool Arena::is_empty_cell(int row, int col)
{
    if (!is_inside_board(row, col))
    {
        return false;
    }

    return board[row][col] == '.';
}

// Place obstacles randomly on the board
void Arena::place_obstacles()
{
    int total_obstacles = flamethrower_count +
                          pit_count +
                          mound_count;

    if (total_obstacles > rows * cols)
    {
        std::cerr << "Too many obstacles for the arena!\n";
        return;
    }

    auto place_obstacle = [&](char symbol, int count)
    {
        for (int i = 0; i < count; i++)
        {
            int row;
            int col;

            do
            {
                row = std::rand() % rows;
                col = std::rand() % cols;
            }
            while (!is_empty_cell(row, col));

            board[row][col] = symbol;
        }
    };

    place_obstacle('F', flamethrower_count);
    place_obstacle('P', pit_count);
    place_obstacle('M', mound_count);

    std::cout << "Placed obstacles:\n";
    std::cout << "Flamethrowers: " << flamethrower_count << '\n';
    std::cout << "Pits: " << pit_count << '\n';
    std::cout << "Mounds: " << mound_count << '\n';
}

    // Find, compile, and load all robot source files
bool Arena::load_robots()
{
    std::cout << "\nLoading robots...\n";

    const std::string robot_folder = "robots/";

    if (!std::filesystem::exists(robot_folder))
    {
        std::cerr << "The robots folder does not exist!\n";
        return false;
    }

    for (const auto& entry :
         std::filesystem::directory_iterator(robot_folder))
    {
        if (!entry.is_regular_file())
        {
            continue;
        }

        std::string filename = entry.path().filename().string();

        // Only load files that start with Robot_ and end with .cpp
        if (filename.rfind("Robot_", 0) != 0 ||
            entry.path().extension() != ".cpp")
        {
            continue;
        }

        std::string source_file = entry.path().string();
        std::string library_name =
            "lib" + entry.path().stem().string() + ".so";

        std::cout << "Compiling " << source_file << "...\n";

        std::string compile_command =
            "g++ -shared -fPIC -o \"" + library_name +
            "\" \"" + source_file +
            "\" RobotBase.o -I. -std=c++20";

        if (std::system(compile_command.c_str()) != 0)
        {
            std::cerr << "Could not compile " << source_file << '\n';
            continue;
        }

        // Load the compiled shared library
        void* handle = dlopen(
            ("./" + library_name).c_str(),
            RTLD_LAZY
        );

        if (handle == nullptr)
        {
            std::cerr << "Could not load " << library_name
                      << ": " << dlerror() << '\n';
            continue;
        }

        // Find the create_robot function
        dlerror();

        RobotFactory create_robot =
            reinterpret_cast<RobotFactory>(
                dlsym(handle, "create_robot")
            );

        const char* error = dlerror();

        if (error != nullptr || create_robot == nullptr)
        {
            std::cerr << "Could not find create_robot in "
                      << library_name << '\n';

            dlclose(handle);
            continue;
        }

        // Create the robot
        RobotBase* robot = create_robot();

        if (robot == nullptr)
        {
            std::cerr << "Could not create robot from "
                      << library_name << '\n';

            dlclose(handle);
            continue;
        }

        RobotInfo info;

        info.robot = robot;
        info.library_handle = handle;
        info.library_name = library_name;
        info.symbol = '\0';
        info.grenades_used = 0;

        robots.push_back(info);

        std::cout << "Loaded robot: " << filename << '\n';
    }

    if (robots.size() < 2)
    {
        std::cerr << "At least two robots are needed to play!\n";
        return false;
    }

    std::cout << "Successfully loaded "
              << robots.size() << " robots.\n";

    return true;
}

// Place all robots in random empty locations
//void Arena::place_robots()
bool Arena::place_robots()
{
    std::cout << "\nPlacing robots...\n";

    int empty_cells = 0;

    // Count available spaces
    for (int row = 0; row < rows; row++)
    {
        for (int col = 0; col < cols; col++)
        {
            if (is_empty_cell(row, col))
            {
                empty_cells++;
            }
        }
    }

    if (static_cast<int>(robots.size()) > empty_cells)
    {
        std::cerr << "Not enough empty spaces for all robots!\n";
        return false;
    }

    for (std::size_t i = 0; i < robots.size(); i++)
    {
        int row;
        int col;

        do
        {
            row = std::rand() % rows;
            col = std::rand() % cols;
        }
        while (!is_empty_cell(row, col));

        // Give each robot a unique display character
        // All living robots use R so the robot AI can recognize enemies
        char symbol = 'R';

        robots[i].symbol = symbol;
        robots[i].robot->m_character = symbol;
        robots[i].robot->m_name =
            robots[i].library_name.substr(
                3,
                robots[i].library_name.find(".so") - 3
            );

        robots[i].robot->set_boundaries(rows, cols);
        robots[i].robot->move_to(row, col);

        board[row][col] = symbol;

        std::cout << robots[i].robot->m_name
                  << " placed at ("
                  << row << ", " << col << ")\n";
    }

    return true;
}


// Display the arena board
void Arena::display_board()
{
    std::cout << "\n";

    // Print column numbers
    std::cout << "   ";
    for (int col = 0; col < cols; col++)
    {
        std::cout << col % 10 << "  ";
    }

    std::cout << '\n';

    // Print each row
    for (int row = 0; row < rows; row++)
    {
        std::cout << row << "  ";

        for (int col = 0; col < cols; col++)
        {
            std::cout << board[row][col] << " ";
        }

        std::cout << '\n';
    }

    std::cout << '\n';
}

// Display information about every robot
void Arena::display_robot_stats()
{
    std::cout << "\n========== ROBOT STATS ==========\n";

    for (auto& info : robots)
    {
        std::cout << info.symbol << ": "
                  << info.robot->print_stats();

        std::cout << '\n';
    }

    std::cout << "=================================\n";
}

// Scan the arena in the selected radar direction
std::vector<RadarObj> Arena::scan_radar(
    RobotBase* robot,
    int radar_direction)
{
    std::vector<RadarObj> results;

    // Make sure the direction is valid
    if (radar_direction < 0 || radar_direction > 8)
    {
        return results;
    }

    int current_row;
    int current_col;

    robot->get_current_location(current_row, current_col);

    // Direction 0 scans the eight surrounding cells
    if (radar_direction == 0)
    {
        for (int direction = 1; direction <= 8; direction++)
        {
            int row = current_row + directions[direction].first;
            int col = current_col + directions[direction].second;

            if (is_inside_board(row, col) &&
                board[row][col] != '.')
            {
                results.emplace_back(board[row][col], row, col);
            }
        }

        return results;
    }

    // Scan in a three-cell-wide path
    int delta_row = directions[radar_direction].first;
    int delta_col = directions[radar_direction].second;

    // Sideways direction perpendicular to the selected direction
    int side_row = -delta_col;
    int side_col = delta_row;

    // Continue scanning until the edge of the board
    int distance = 1;

    while (true)
    {
        int center_row = current_row + delta_row * distance;
        int center_col = current_col + delta_col * distance;

        bool found_cell = false;

        // Check the center and the cells on either side
        for (int side = -1; side <= 1; side++)
        {
            int row = center_row + side_row * side;
            int col = center_col + side_col * side;

            if (is_inside_board(row, col))
            {
                found_cell = true;

                if (board[row][col] != '.' &&
                    !(row == current_row && col == current_col))
                {
                    results.emplace_back(board[row][col], row, col);
                }
            }
        }

        // Stop when the entire scan is outside the board
        if (!found_cell)
        {
            break;
        }

        distance++;
    }

    return results;
}

// Apply damage to a robot
void Arena::apply_damage(RobotInfo& target, int damage)
{
    if (target.robot->get_health() <= 0)
    {
        return;
    }

    // Armor reduces damage by 10 percent per armor level
    int armor = target.robot->get_armor();
    int actual_damage = damage * (100 - armor * 10) / 100;

    target.robot->take_damage(actual_damage);

    // Armor decreases by one after being hit
    if (armor > 0)
    {
        target.robot->reduce_armor(1);
    }

    std::cout << target.robot->m_name
              << " takes " << actual_damage
              << " damage. Health: "
              << target.robot->get_health() << '\n';

    // Dead robots remain on the board as X
    if (target.robot->get_health() <= 0)
    {
        int row;
        int col;

        target.robot->get_current_location(row, col);
        board[row][col] = 'X';

        std::cout << target.robot->m_name
                  << " has been destroyed!\n";
    }
}

// Handle a robot's weapon attack
void Arena::handle_shot(
    RobotInfo& shooter,
    int shot_row,
    int shot_col)
{
    RobotBase* robot = shooter.robot;

    int start_row;
    int start_col;

    robot->get_current_location(start_row, start_col);

    if (!is_inside_board(shot_row, shot_col))
    {
        std::cout << "Shot is outside the arena!\n";
        return;
    }

    std::cout << robot->m_name << " fires!\n";

    WeaponType weapon = robot->get_weapon();

    // HAMMER: Hits one adjacent cell
    if (weapon == hammer)
    {
        int distance = std::max(
            std::abs(shot_row - start_row),
            std::abs(shot_col - start_col)
        );

        if (distance != 1)
        {
            return;
        }

        RobotInfo* target = find_robot(shot_row, shot_col);

        if (target != nullptr)
        {
            apply_damage(
                *target,
                50 + std::rand() % 11
            );
        }
    }

    // GRENADE: Explodes in a 3x3 area
    else if (weapon == grenade)
{
    if (shooter.grenades_used >= 10)
    {
        std::cout << "No grenades remaining!\n";
        return;
    }

    if (robot->get_grenades() <= 0)
    {
        std::cout << "No grenades remaining!\n";
        return;
    }

    shooter.grenades_used++;
    robot->decrement_grenades();

        for (int row = shot_row - 1; row <= shot_row + 1; row++)
        {
            for (int col = shot_col - 1; col <= shot_col + 1; col++)
            {
                RobotInfo* target = find_robot(row, col);

                if (target != nullptr && target->robot != robot)
                {
                    apply_damage(
                        *target,
                        10 + std::rand() % 31
                    );
                }
            }
        }
    }

    // RAILGUN: Travels in a straight line
    
// RAILGUN: Fires in a straight line all the way to the edge of the board
else if (weapon == railgun)
{
    int row_change = shot_row - start_row;
    int col_change = shot_col - start_col;

    // Determine the direction of the shot
    int row_step = (row_change > 0) ? 1 :
                   (row_change < 0) ? -1 : 0;

    int col_step = (col_change > 0) ? 1 :
                   (col_change < 0) ? -1 : 0;

    // Do not allow shots with no direction
    if (row_step == 0 && col_step == 0)
    {
        return;
    }

    // Only allow horizontal, vertical, or diagonal shots
    if (row_change != 0 && col_change != 0 &&
        std::abs(row_change) != std::abs(col_change))
    {
        return;
    }

    // Continue firing until the shot reaches the board edge
    int row = start_row + row_step;
    int col = start_col + col_step;

    while (is_inside_board(row, col))
    {
        RobotInfo* target = find_robot(row, col);

        // Damage every enemy robot along the path
        if (target != nullptr && target->robot != robot)
        {
            apply_damage(
                *target,
                10 + std::rand() % 11
            );
        }

        row += row_step;
        col += col_step;
    }
}


    // FLAMETHROWER: Three cells wide and four cells away

    // FLAMETHROWER: Three cells wide and four cells long
    else if (weapon == flamethrower)
    {
        int row_change = shot_row - start_row;
        int col_change = shot_col - start_col;

        // Determine how far away the requested target is
        int steps = std::max(
            std::abs(row_change),
            std::abs(col_change)
        );

        // Only allow horizontal, vertical, or diagonal attacks
        if ((row_change != 0 && col_change != 0 &&
             std::abs(row_change) != std::abs(col_change)) ||
            steps == 0 || steps > 4)
        {
            std::cout << "Invalid flamethrower target!\n";
            return;
        }

        // Determine attack direction
        int row_step = (row_change == 0) ? 0 :
                       row_change / std::abs(row_change);

        int col_step = (col_change == 0) ? 0 :
                       col_change / std::abs(col_change);

        // Calculate the direction perpendicular to the attack
        int side_row = -col_step;
        int side_col = row_step;


        // Attack three cells wide and four cells long
        for (int distance = 1; distance <= 4; distance++)
        {
            for (int side = -1; side <= 1; side++)
            {
                int row = start_row + row_step * distance
                          + side_row * side;

                int col = start_col + col_step * distance
                          + side_col * side;

                if (!is_inside_board(row, col))
                {
                    continue;
                }

                RobotInfo* target = find_robot(row, col);

                if (target != nullptr && target->robot != robot)
                {
                    apply_damage(
                        *target,
                        30 + std::rand() % 21
                    );
                }
            }
        }
    }
}


// Find a living robot at a specific location
RobotInfo* Arena::find_robot(int row, int col)
{
    if (!is_inside_board(row, col))
    {
        return nullptr;
    }

    for (auto& info : robots)
    {
        int robot_row;
        int robot_col;

        info.robot->get_current_location(robot_row, robot_col);

        if (robot_row == row &&
            robot_col == col &&
            info.robot->get_health() > 0)
        {
            return &info;
        }
    }

    return nullptr;
}

// Update a robot's position on the board
void Arena::update_robot_position(RobotInfo& info)
{
    if (info.robot->get_health() <= 0)
    {
        return;
    }

    int row;
    int col;

    info.robot->get_current_location(row, col);

    if (is_inside_board(row, col))
    {
        board[row][col] = info.symbol;
    }
}

// Move a robot in the selected direction

// Move a robot in the selected direction
void Arena::handle_movement(
    RobotInfo& current_robot,
    int direction,
    int distance)
{
    RobotBase* robot = current_robot.robot;

    if (robot->get_health() <= 0 ||
        direction < 1 || direction > 8 ||
        distance <= 0)
    {
        return;
    }

    int current_row;
    int current_col;

    robot->get_current_location(current_row, current_col);

    int max_distance = std::min(
        distance,
        robot->get_move_speed()
    );

    int row_change = directions[direction].first;
    int col_change = directions[direction].second;

    // Remember the terrain underneath the robot
    char current_underlay = current_robot.underlay;

    for (int step = 1; step <= max_distance; step++)
    {
        int new_row = current_row + row_change;
        int new_col = current_col + col_change;

        if (!is_inside_board(new_row, new_col))
        {
            break;
        }

        char cell = board[new_row][new_col];

        // Robots, dead robots, and mounds block movement
        if (cell == 'M' || cell == 'X' || cell == 'R')
        {
            break;
        }

        // Restore the cell the robot is leaving
        board[current_row][current_col] = current_underlay;

        current_row = new_row;
        current_col = new_col;

        robot->move_to(current_row, current_col);

        // Pit: robot becomes stuck
        if (cell == 'P')
        {
            current_underlay = 'P';
            board[current_row][current_col] = 'R';
            robot->disable_movement();

            // Save the terrain underneath the robot for its next turn
            current_robot.underlay = current_underlay;

            std::cout << robot->m_name
                      << " fell into a pit and cannot move!\n";
            
            return;
        }

        // Flamethrower: robot takes damage
        if (cell == 'F')
        {
            current_underlay = 'F';

            int damage = 30 + std::rand() % 21;

            std::cout << robot->m_name
                      << " stepped on a flamethrower!\n";

            apply_damage(current_robot, damage);

            if (robot->get_health() <= 0)
            {
                current_robot.underlay = current_underlay;
                return;
            }
        }
        else
        {
            current_underlay = '.';
        }

        board[current_row][current_col] = 'R';
    }

    // Save the terrain underneath the robot for its next turn
    current_robot.underlay = current_underlay;

    std::cout << robot->m_name
              << " moved to ("
              << current_row << ", "
              << current_col << ").\n";
}


// Count the robots that are still alive
int Arena::count_alive_robots()
{
    int alive = 0;

    for (auto& info : robots)
    {
        if (info.robot->get_health() > 0)
        {
            alive++;
        }
    }

    return alive;
}

// Check whether the game has ended
bool Arena::game_over()
{
    return count_alive_robots() <= 1;
}

// Give one robot its turn
void Arena::take_turn(RobotInfo& current_robot)
{
    RobotBase* robot = current_robot.robot;

    // Dead robots cannot take turns
    if (robot->get_health() <= 0)
    {
        return;
    }

    std::cout << "\n--- " << robot->m_name
              << "'s turn ---\n";

// Ask the robot which direction it wants to scan
int radar_direction = 0;
robot->get_radar_direction(radar_direction);

// Scan the selected direction
std::vector<RadarObj> radar_results =
    scan_radar(robot, radar_direction);

std::cout << "Radar detected "
          << radar_results.size()
          << " objects.\n";

robot->process_radar_results(radar_results);

    // Ask whether the robot wants to shoot
    int shot_row = 0;
    int shot_col = 0;

    if (robot->get_shot_location(shot_row, shot_col))
    {
        handle_shot(current_robot, shot_row, shot_col);
    }
    else
    {
        // If the robot does not shoot, it can move
        int direction = 0;
        int distance = 0;

        robot->get_move_direction(direction, distance);

        handle_movement(current_robot, direction, distance);
    }
}

// Run the RobotWarz game
void Arena::run_game()
{
    std::cout << "\n========== ROBOT WARZ STARTED ==========\n";

    for (int round = 1; round <= max_rounds; round++)
    {
        std::cout << "\n========== ROUND "
                  << round << " ==========\n";

        // Display the current board
        display_board();
        display_robot_stats();

        // Stop if only one or no robots remain
        if (game_over())
        {
            break;
        }

        // Give each robot a turn
        for (auto& info : robots)
        {
            if (game_over())
            {
                break;
            }

            take_turn(info);
        }

        // Pause between rounds if live mode is enabled
        if (game_live && sleep_interval > 0)
        {
            std::this_thread::sleep_for(
                std::chrono::duration<double>(sleep_interval)
            );
        }
    }

    // Show the final board
    std::cout << "\n========== FINAL RESULTS ==========\n";

    display_board();
    display_robot_stats();

    int survivors = count_alive_robots();

    if (survivors == 1)
    {
        for (auto& info : robots)
        {
            if (info.robot->get_health() > 0)
            {
                std::cout << "\nWINNER: "
                          << info.robot->m_name << "!\n";
            }
        }
    }
    else if (survivors == 0)
    {
        std::cout << "\nNo robots survived. It's a draw!\n";
    }
    else
    {
        std::cout << "\nMaximum number of rounds reached!\n";
    }

    std::cout << "\n========== GAME OVER ==========\n";
}

// Set up and start the game
bool Arena::start_game(const std::string& config_file)
{
    // Load the configuration
    if (!load_config(config_file))
    {
        return false;
    }

    // Create the board
    create_board();

    // Load robot source files
    if (!load_robots())
    {
        return false;
    }

    // Make sure all objects can fit
    int total_objects =
        flamethrower_count +
        pit_count +
        mound_count +
        static_cast<int>(robots.size());

    if (total_objects > rows * cols)
    {
        std::cerr << "There are too many objects for this arena!\n";
        return false;
    }

    // Place obstacles and robots
    place_obstacles();

    if (!place_robots())
    {
        return false;
    }

    // Start playing
    run_game();

    return true;
}