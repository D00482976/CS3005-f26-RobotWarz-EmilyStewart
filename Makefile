# Compiler
#CXX = g++
#CXXFLAGS = -std=c++20 -Wall -Wextra -pedantic

# Targets
#all: test_robot

#RobotBase.o: RobotBase.cpp RobotBase.h
#	$(CXX) $(CXXFLAGS) -c RobotBase.cpp

#test_robot: test_robot.cpp RobotBase.o
#	$(CXX) $(CXXFLAGS) test_robot.cpp RobotBase.o -ldl -o test_robot

#clean:
#	rm -f *.o test_robot *.so


CXX = g++
CXXFLAGS = -std=c++20 -Wall -Wextra -pedantic

all: RobotWarz

RobotBase.o: RobotBase.cpp RobotBase.h RadarObj.h
	$(CXX) $(CXXFLAGS) -fPIC -c RobotBase.cpp -o RobotBase.o

RobotWarz: main.cpp Arena.cpp Arena.h RobotBase.o
	$(CXX) $(CXXFLAGS) main.cpp Arena.cpp RobotBase.o -ldl -o RobotWarz

clean:
	rm -f *.o *.so RobotWarz test_robot
