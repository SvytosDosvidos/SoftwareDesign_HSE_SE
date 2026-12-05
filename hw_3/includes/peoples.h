#pragma once

#include <string>

class People {
public:
    People(int universityId, std::string name);
    virtual ~People() = 0;
private:
    int universityId_;
    std::string name_;
};

class Student : public People {
public:
    Student(int universityId, std::string name);
    ~Student() override = default;
};

class Teacher : public People {
public:
    Teacher(int universityId, std::string name);
    ~Teacher() override = default;
};