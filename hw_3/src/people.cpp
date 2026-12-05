#include "../includes/peoples.h"

People::People(int universityId, std::string name) :
    universityId_(universityId), name_(std::move(name)) {}

People::~People() = default;

Student::Student(int universityId, std::string name) :
    People(universityId, std::move(name)) {}

Teacher::Teacher(int universityId, std::string name) :
    People(universityId, std::move(name)) {}