#include "RobotBase.h"
#include <vector>
#include <iostream>
#include <algorithm>
#include <cstdlib>

class Robot_Ratboy : public RobotBase 
{
private:
    bool m_moving_down = true; // Tracks vertical movement direction
    int m_radar_direction = 1;
    int to_shoot_row = -1;   // Tracks the row of the next target to shoot
    int to_shoot_col = -1;   // Tracks the column of the next target to shoot
    

    std::vector<RadarObj> known_obstacles; // Permanent obstacle list

    // Helper function to determine if a cell is an obstacle
    bool is_obstacle(int row, int col) const 
    {
        return std::any_of(known_obstacles.begin(), known_obstacles.end(), 
                           [&](const RadarObj& obj) {
                               return obj.m_row == row && obj.m_col == col;
                           });
    }

    // Clears the target when no enemy is found
    void clear_target() 
    {
        to_shoot_row = -1;
        to_shoot_col = -1;
    }

    // Helper function to add an obstacle to the list if it's not already there
    void add_obstacle(const RadarObj& obj) 
    {
        //if (obj.m_type == 'M' || obj.m_type == 'P' || obj.m_type == 'F' && 
        //    !is_obstacle(obj.m_row, obj.m_col)) 
        if ((obj.m_type == 'M' || obj.m_type == 'P' || obj.m_type == 'F') &&
            !is_obstacle(obj.m_row, obj.m_col))
        {
            known_obstacles.push_back(obj);
        }
    }

public:
    Robot_Ratboy() : RobotBase(3, 4, railgun) {} // Initialize with 3 movement, 4 armor, railgun

    
    virtual void get_radar_direction(int& direction) override
{
    // Scan one direction, then rotate to the next direction
    direction = m_radar_direction;
    m_radar_direction = (m_radar_direction % 8) + 1;
}

    // Processes radar results and updates known obstacles and target
    virtual void process_radar_results(
    const std::vector<RadarObj>& radar_results) override
{

    int current_row;
    int current_col;
    get_current_location(current_row, current_col);

    int closest_distance = 999999;

    for (const auto& obj : radar_results)
    {
        add_obstacle(obj);

        if (obj.m_type == 'R')
        {
            int row_difference = std::abs(obj.m_row - current_row);
            int col_difference = std::abs(obj.m_col - current_col);

            int distance = std::max(row_difference, col_difference);

            if (distance < closest_distance)
            {
                closest_distance = distance;
                to_shoot_row = obj.m_row;
                to_shoot_col = obj.m_col;
            }
        }
    }
}

    // Determines the next shot location
    virtual bool get_shot_location(
    int& shot_row,
    int& shot_col) override
{
    if (to_shoot_row == -1 || to_shoot_col == -1)
    {
        return false;
    }

    int current_row;
    int current_col;
    get_current_location(current_row, current_col);

    int row_difference = std::abs(to_shoot_row - current_row);
    int col_difference = std::abs(to_shoot_col - current_col);

    // Railgun can only shoot horizontally,
    // vertically, or diagonally
    if (row_difference == 0 ||
        col_difference == 0 ||
        row_difference == col_difference)
    {
        shot_row = to_shoot_row;
        shot_col = to_shoot_col;

        clear_target();
        return true;
    }

    // Target is not lined up, so move toward it instead
    return false;
}

    // Determines the next movement direction
void get_move_direction(
    int& move_direction,
    int& move_distance) override
{
    int current_row;
    int current_col;

    get_current_location(current_row, current_col);

    // If an enemy was detected, move toward it
    if (to_shoot_row != -1 && to_shoot_col != -1)
    {
        int row_step = (to_shoot_row > current_row) ? 1 :
                       (to_shoot_row < current_row) ? -1 : 0;

        int col_step = (to_shoot_col > current_col) ? 1 :
                       (to_shoot_col < current_col) ? -1 : 0;

        // Convert movement into one of the eight directions
        if (row_step == -1 && col_step == 0)
            move_direction = 1;
        else if (row_step == -1 && col_step == 1)
            move_direction = 2;
        else if (row_step == 0 && col_step == 1)
            move_direction = 3;
        else if (row_step == 1 && col_step == 1)
            move_direction = 4;
        else if (row_step == 1 && col_step == 0)
            move_direction = 5;
        else if (row_step == 1 && col_step == -1)
            move_direction = 6;
        else if (row_step == 0 && col_step == -1)
            move_direction = 7;
        else if (row_step == -1 && col_step == -1)
            move_direction = 8;
        else
        {
            move_direction = 0;
            move_distance = 0;
            return;
        }

        int distance = std::max(
            std::abs(to_shoot_row - current_row),
            std::abs(to_shoot_col - current_col)
        );

        move_distance = std::min(get_move_speed(), distance);

        return;
    }

    // Random movement if no enemy is detected
    move_direction = (std::rand() % 8) + 1;
    move_distance = 1;
}

};

// Factory function to create Robot_Ratboy
extern "C" RobotBase* create_robot() 
{
    return new Robot_Ratboy();
}