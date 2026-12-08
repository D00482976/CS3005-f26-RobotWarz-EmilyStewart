#ifndef ARENA_H
#define ARENA_H

#include "RobotBase.h"
#include <dlfcn.h>

#include <vector>
#include <string>

// Stores information about each robot
struct RobotInfo
{
    RobotBase* robot;
    void* library_handle;
    std::string library_name;
    char symbol;
    int grenades_used;
    char underlay = '.';
};

// The Arena manages the entire RobotWarz game
class Arena
{
private:

    // Board settings
    int rows;
    int cols;
    int max_rounds;
    double sleep_interval;
    bool game_live;

    // Number of obstacles
    int flamethrower_count;
    int pit_count;
    int mound_count;

    // The game board
    std::vector<std::vector<char>> board;

    // All robots loaded into the game
    std::vector<RobotInfo> robots;

    // Setup functions
    bool load_config(const std::string& filename);
    void create_board();
    void place_obstacles();
    bool load_robots();
    ///////
    bool place_robots();

    // Display functions
    void display_board();
    void display_robot_stats();

    // Game management
    void run_game();
    void take_turn(RobotInfo& current_robot);
    int count_alive_robots();
    bool game_over();

    // Radar
    std::vector<RadarObj> scan_radar(
        RobotBase* robot,
        int radar_direction
    );

    // Shooting and damage
    void handle_shot(
        RobotInfo& shooter,
        int shot_row,
        int shot_col
    );

    void apply_damage(
        RobotInfo& target,
        int damage
    );

    // Movement
    void handle_movement(
        RobotInfo& current_robot,
        int direction,
        int distance
    );

    // Helper functions
    bool is_inside_board(int row, int col);
    bool is_empty_cell(int row, int col);
    RobotInfo* find_robot(int row, int col);
    void update_robot_position(RobotInfo& robot);

public:

    // Constructor
    Arena();

    // Destructor
    ~Arena();

    // Starts the game
    bool start_game(const std::string& config_file);
};

#endif
