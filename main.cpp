
// Compile: g++ -std=c++17 main.cpp -lsfml-graphics -lsfml-window -lsfml-system -O2 -o OceanRouteNav
// Run: ./OceanRouteNav
// 
// OceanRoute Nav - Maritime Route Visualization System
// Reads Routes.txt, PortCharges.txt, and optionally PortsCoords.txt and map.png
// Implements Dijkstra, A*, multi-leg routing, docking queues, and interactive visualization

#include <SFML/Graphics.hpp>
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <cmath>
#include <ctime>
#include <algorithm>
#include <limits>

using namespace std;

// ==================== UI Theme & Colors ====================
namespace UITheme {
    // Primary Colors
    const sf::Color DeepOceanBlue(10, 25, 47);      // #0A192F
    const sf::Color MaritimeTeal(0, 173, 181);     // #00ADB5
    const sf::Color CoralOrange(255, 107, 53);     // #FF6B35
    const sf::Color ArcticWhite(240, 244, 248);    // #F0F4F8
    
    // Secondary Colors
    const sf::Color PortGold(255, 183, 3);         // #FFB703
    const sf::Color StormGray(108, 117, 125);       // #6C757D
    const sf::Color SuccessGreen(6, 214, 160);      // #06D6A0
    const sf::Color WarningRed(239, 71, 111);       // #EF476F
    
    // UI Element Colors
    const sf::Color PanelBackground(15, 30, 55, 240);  // Semi-transparent dark
    const sf::Color ButtonDefault(0, 173, 181, 200);
    const sf::Color ButtonHover(0, 173, 181, 255);
    const sf::Color ButtonActive(255, 107, 53, 255);
    const sf::Color InputBackground(25, 40, 65, 255);
    const sf::Color InputBorder(0, 173, 181, 150);
    const sf::Color TextPrimary(240, 244, 248);
    const sf::Color TextSecondary(180, 190, 200);
    const sf::Color TextMuted(120, 130, 140);
}

// ==================== Custom Data Structures (No STL containers) ====================

// Simple dynamic array template
template<typename T>
class DynamicArray {
private:
    T* data;
    int capacity;
    int size;

    void resize() {
        capacity = capacity == 0 ? 4 : capacity * 2;
        T* newData = new T[capacity];
        for (int i = 0; i < size; i++) {
            newData[i] = data[i];
        }
        delete[] data;
        data = newData;
    }

public:
    DynamicArray() : data(nullptr), capacity(0), size(0) {}

    // Copy constructor - CRITICAL to prevent memory corruption
    DynamicArray(const DynamicArray& other) : data(nullptr), capacity(0), size(0) {
        if (other.size > 0) {
            capacity = other.capacity;
            size = other.size;
            data = new T[capacity];
            for (int i = 0; i < size; i++) {
                data[i] = other.data[i];
            }
        }
    }

    // Copy assignment operator - CRITICAL to prevent memory corruption
    DynamicArray& operator=(const DynamicArray& other) {
        if (this != &other) {
            // Delete existing data
            delete[] data;
            
            // Copy new data
            if (other.size > 0) {
                capacity = other.capacity;
                size = other.size;
                data = new T[capacity];
                for (int i = 0; i < size; i++) {
                    data[i] = other.data[i];
                }
            } else {
                data = nullptr;
                capacity = 0;
                size = 0;
            }
        }
        return *this;
    }

    ~DynamicArray() {
        delete[] data;
    }

    void push_back(const T& val) {
        if (size >= capacity) resize();
        data[size++] = val;
    }

    T& operator[](int idx) { return data[idx]; }
    const T& operator[](int idx) const { return data[idx]; }
    int getSize() const { return size; }
    bool empty() const { return size == 0; }

    void clear() {
        delete[] data;
        data = nullptr;
        capacity = 0;
        size = 0;
    }
    
    // Efficiently reduce size (for PriorityQueue optimization)
    void setSize(int newSize) {
        if (newSize < 0 || newSize > size) return;
        size = newSize;
    }
    
    // Remove element at index by shifting elements left
    void removeAt(int index) {
        if (index < 0 || index >= size) return;
        
        // Shift all elements after index to the left
        for (int i = index; i < size - 1; i++) {
            data[i] = data[i + 1];
        }
        size--;
    }
};

bool dynamicArrayContains(const DynamicArray<string>& arr, const string& value) {
    for (int i = 0; i < arr.getSize(); i++) {
        if (arr[i] == value) return true;
    }
    return false;
}

// Simple string hash function
unsigned int hashString(const string& str) {
    unsigned int hash = 5381;
    for (char c : str) {
        hash = ((hash << 5) + hash) + c;
    }
    return hash;
}

// Custom Hash Map implementation
template<typename V>
class HashMap {
private:
    struct Entry {
        string key;
        V value;
        bool occupied;
        Entry() : occupied(false) {}
    };

    Entry* table;
    int capacity;
    int size;

    int findSlot(const string& key) const {
        int idx = hashString(key) % capacity;
        int start = idx;
        while (table[idx].occupied && table[idx].key != key) {
            idx = (idx + 1) % capacity;
            if (idx == start) return -1;
        }
        return idx;
    }

    void rehash() {
        Entry* oldTable = table;
        int oldCapacity = capacity;
        capacity *= 2;
        table = new Entry[capacity];
        size = 0;

        for (int i = 0; i < oldCapacity; i++) {
            if (oldTable[i].occupied) {
                insert(oldTable[i].key, oldTable[i].value);
            }
        }
        delete[] oldTable;
    }

public:
    HashMap() : capacity(128), size(0) {
        table = new Entry[capacity];
    }

    // Copy constructor - CRITICAL to prevent memory corruption
    HashMap(const HashMap& other) : capacity(other.capacity), size(0) {
        table = new Entry[capacity];
        for (int i = 0; i < other.capacity; i++) {
            if (other.table[i].occupied) {
                insert(other.table[i].key, other.table[i].value);
            }
        }
    }

    // Copy assignment operator - CRITICAL to prevent memory corruption
    HashMap& operator=(const HashMap& other) {
        if (this != &other) {
            // Delete existing table
            delete[] table;
            
            // Copy new data
            capacity = other.capacity;
            size = 0;
            table = new Entry[capacity];
            for (int i = 0; i < other.capacity; i++) {
                if (other.table[i].occupied) {
                    insert(other.table[i].key, other.table[i].value);
                }
            }
        }
        return *this;
    }

    ~HashMap() {
        delete[] table;
    }

    void insert(const string& key, const V& value) {
        if (size >= capacity * 0.7) rehash();
        int idx = findSlot(key);
        if (idx >= 0) {
            table[idx].key = key;
            table[idx].value = value;
            if (!table[idx].occupied) {
                table[idx].occupied = true;
                size++;
            }
        }
    }

    bool contains(const string& key) const {
        int idx = findSlot(key);
        return idx >= 0 && table[idx].occupied;
    }

    V& get(const string& key) {
        int idx = findSlot(key);
        if (idx < 0 || !table[idx].occupied) {
            throw runtime_error("Key not found in HashMap: " + key);
        }
        return table[idx].value;
    }

    const V& get(const string& key) const {
        int idx = findSlot(key);
        if (idx < 0 || !table[idx].occupied) {
            throw runtime_error("Key not found in HashMap: " + key);
        }
        return table[idx].value;
    }

    DynamicArray<string> keys() const {
        DynamicArray<string> result;
        for (int i = 0; i < capacity; i++) {
            if (table[i].occupied) {
                result.push_back(table[i].key);
            }
        }
        return result;
    }
};

// Queue node for FIFO docking queue
template<typename T>
struct QueueNode {
    T data;
    QueueNode* next;
    QueueNode(const T& d) : data(d), next(nullptr) {}
};

// Custom Queue implementation
template<typename T>
class Queue {
private:
    QueueNode<T>* front;
    QueueNode<T>* rear;
    int count;

public:
    Queue() : front(nullptr), rear(nullptr), count(0) {}

    // Copy constructor - CRITICAL to prevent memory corruption
    Queue(const Queue& other) : front(nullptr), rear(nullptr), count(0) {
        QueueNode<T>* curr = other.front;
        while (curr) {
            enqueue(curr->data);
            curr = curr->next;
        }
    }

    // Copy assignment operator - CRITICAL to prevent memory corruption
    Queue& operator=(const Queue& other) {
        if (this != &other) {
            // Clear existing data
            clear();
            
            // Copy new data
            QueueNode<T>* curr = other.front;
            while (curr) {
                enqueue(curr->data);
                curr = curr->next;
            }
        }
        return *this;
    }

    ~Queue() { clear(); }

    void enqueue(const T& data) {
        QueueNode<T>* node = new QueueNode<T>(data);
        if (rear == nullptr) {
            front = rear = node;
        }
        else {
            rear->next = node;
            rear = node;
        }
        count++;
    }

    T dequeue() {
        if (isEmpty()) throw runtime_error("Queue empty");
        QueueNode<T>* temp = front;
        T data = temp->data;
        front = front->next;
        if (front == nullptr) rear = nullptr;
        delete temp;
        count--;
        return data;
    }

    bool isEmpty() const { return front == nullptr; }
    int size() const { return count; }

    void clear() {
        while (front) {
            QueueNode<T>* temp = front;
            front = front->next;
            delete temp;
        }
        rear = nullptr;
        count = 0;
    }

    QueueNode<T>* getFront() const { return front; }
};

// Priority Queue for Dijkstra/A*
template<typename T>
struct PQNode {
    T data;
    double priority;
    PQNode() : priority(0) {} // Default constructor (required for DynamicArray)
    PQNode(const T& d, double p) : data(d), priority(p) {}
};

template<typename T>
class PriorityQueue {
private:
    DynamicArray<PQNode<T>> heap;

    int parent(int i) { return (i - 1) / 2; }
    int left(int i) { return 2 * i + 1; }
    int right(int i) { return 2 * i + 2; }

    void heapifyUp(int i) {
        while (i > 0 && heap[parent(i)].priority > heap[i].priority) {
            swap(heap[i], heap[parent(i)]);
            i = parent(i);
        }
    }

    void heapifyDown(int i) {
        int smallest = i;
        int l = left(i);
        int r = right(i);

        if (l < heap.getSize() && heap[l].priority < heap[smallest].priority)
            smallest = l;
        if (r < heap.getSize() && heap[r].priority < heap[smallest].priority)
            smallest = r;

        if (smallest != i) {
            swap(heap[i], heap[smallest]);
            heapifyDown(smallest);
        }
    }

    void swap(PQNode<T>& a, PQNode<T>& b) {
        PQNode<T> temp = a;
        a = b;
        b = temp;
    }

public:
    void push(const T& data, double priority) {
        heap.push_back(PQNode<T>(data, priority));
        heapifyUp(heap.getSize() - 1);
    }

    T pop() {
        if (empty()) throw runtime_error("PQ empty");
        T result = heap[0].data;
        
        // Move last element to root and reduce size
        if (heap.getSize() > 1) {
            heap[0] = heap[heap.getSize() - 1];
            // Efficiently reduce size without copying entire array
            heap.setSize(heap.getSize() - 1);
            heapifyDown(0);
        } else {
            // Clear heap when empty
            heap.clear();
        }
        
        return result;
    }

    bool empty() const { return heap.empty(); }
};

// Linked List for multi-leg routes
template<typename T>
struct LinkedListNode {
    T data;
    LinkedListNode* next;
    LinkedListNode(const T& d) : data(d), next(nullptr) {}
};

template<typename T>
class LinkedList {
private:
    LinkedListNode<T>* head;
    int count;

public:
    LinkedList() : head(nullptr), count(0) {}

    // Copy constructor - CRITICAL to prevent memory corruption
    LinkedList(const LinkedList& other) : head(nullptr), count(0) {
        LinkedListNode<T>* curr = other.head;
        while (curr) {
            append(curr->data);
            curr = curr->next;
        }
    }

    // Copy assignment operator - CRITICAL to prevent memory corruption
    LinkedList& operator=(const LinkedList& other) {
        if (this != &other) {
            // Clear existing data
            clear();
            
            // Copy new data
            LinkedListNode<T>* curr = other.head;
            while (curr) {
                append(curr->data);
                curr = curr->next;
            }
        }
        return *this;
    }

    ~LinkedList() { clear(); }

    void append(const T& data) {
        LinkedListNode<T>* node = new LinkedListNode<T>(data);
        if (!head) {
            head = node;
        }
        else {
            LinkedListNode<T>* curr = head;
            while (curr->next) curr = curr->next;
            curr->next = node;
        }
        count++;
    }

    LinkedListNode<T>* getHead() const { return head; }
    int size() const { return count; }
    bool isEmpty() const { return head == nullptr; }

    void clear() {
        while (head) {
            LinkedListNode<T>* temp = head;
            head = head->next;
            delete temp;
        }
        count = 0;
    }

    bool removeValue(const T& value) {
        if (!head) return false;
        if (head->data == value) {
            LinkedListNode<T>* temp = head;
            head = head->next;
            delete temp;
            count--;
            return true;
        }
        LinkedListNode<T>* curr = head;
        while (curr->next) {
            if (curr->next->data == value) {
                LinkedListNode<T>* temp = curr->next;
                curr->next = temp->next;
                delete temp;
                count--;
                return true;
            }
            curr = curr->next;
        }
        return false;
    }

    bool removeAt(int index) {
        if (index < 0 || index >= count || !head) return false;
        if (index == 0) {
            LinkedListNode<T>* temp = head;
            head = head->next;
            delete temp;
            count--;
            return true;
        }
        LinkedListNode<T>* curr = head;
        for (int i = 0; curr && i < index - 1; i++) {
            curr = curr->next;
        }
        if (!curr || !curr->next) return false;
        LinkedListNode<T>* temp = curr->next;
        curr->next = temp->next;
        delete temp;
        count--;
        return true;
    }
};

template<typename T>
bool linkedListContains(const LinkedList<T>& list, const T& value) {
    LinkedListNode<T>* node = list.getHead();
    while (node) {
        if (node->data == value) return true;
        node = node->next;
    }
    return false;
}


// ==================== UI Component Structures ====================
struct Button {
    sf::RectangleShape rect;
    sf::Text text;
    bool isHovered;
    bool isPressed;
    string id;
    
    Button() : isHovered(false), isPressed(false) {}
    
    void setPosition(float x, float y) {
        rect.setPosition(x, y);
        // Center text in button
        sf::FloatRect textBounds = text.getLocalBounds();
        text.setPosition(x + (rect.getSize().x - textBounds.width) / 2,
                        y + (rect.getSize().y - textBounds.height) / 2 - 5);
    }
    
    bool contains(float x, float y) const {
        return rect.getGlobalBounds().contains(x, y);
    }
    
    void updateHover(float x, float y) {
        isHovered = contains(x, y);
        if (isHovered) {
            rect.setFillColor(UITheme::ButtonHover);
            rect.setOutlineThickness(2);
            rect.setOutlineColor(UITheme::MaritimeTeal);
        } else {
            rect.setFillColor(UITheme::ButtonDefault);
            rect.setOutlineThickness(1);
            rect.setOutlineColor(UITheme::MaritimeTeal);
        }
    }
};

struct Dropdown {
    sf::RectangleShape rect;
    sf::Text label;
    sf::Text selectedText;
    DynamicArray<string> options;
    bool isOpen;
    int selectedIndex;
    float itemHeight;
    
    Dropdown() : isOpen(false), selectedIndex(-1), itemHeight(30.0f) {}
    
    bool contains(float x, float y) const {
        return rect.getGlobalBounds().contains(x, y);
    }
    
    void addOption(const string& option) {
        options.push_back(option);
        if (selectedIndex == -1 && options.getSize() > 0) {
            selectedIndex = 0;
        }
    }
    
    string getSelected() const {
        if (selectedIndex >= 0 && selectedIndex < options.getSize()) {
            return options[selectedIndex];
        }
        return "";
    }
};

struct Slider {
    sf::RectangleShape track;
    sf::CircleShape handle;
    sf::Text label;
    sf::Text valueText;
    float minValue;
    float maxValue;
    float currentValue;
    bool isDragging;
    
    Slider() : minValue(0), maxValue(100), currentValue(50), isDragging(false) {}
    
    void setValue(float value) {
        currentValue = value;
        if (currentValue < minValue) currentValue = minValue;
        if (currentValue > maxValue) currentValue = maxValue;
        updateHandlePosition();
    }
    
    void updateHandlePosition() {
        float trackWidth = track.getSize().x;
        float ratio = (currentValue - minValue) / (maxValue - minValue);
        float x = track.getPosition().x + ratio * trackWidth;
        handle.setPosition(x - handle.getRadius(), track.getPosition().y + track.getSize().y / 2 - handle.getRadius());
    }
    
    bool handleContains(float x, float y) const {
        return handle.getGlobalBounds().contains(x, y);
    }
    
    void updateFromMouse(float x) {
        float trackLeft = track.getPosition().x;
        float trackWidth = track.getSize().x;
        float ratio = (x - trackLeft) / trackWidth;
        if (ratio < 0) ratio = 0;
        if (ratio > 1) ratio = 1;
        setValue(minValue + ratio * (maxValue - minValue));
    }
};

// ==================== Time Handling ====================

struct Time {
    int hour, minute;

    Time() : hour(0), minute(0) {}
    Time(int h, int m) : hour(h), minute(m) {}

    int toMinutes() const { return hour * 60 + minute; }

    static Time fromMinutes(int m) {
        return Time(m / 60, m % 60);
    }

    bool operator<(const Time& other) const {
        return toMinutes() < other.toMinutes();
    }

    bool operator<=(const Time& other) const {
        return toMinutes() <= other.toMinutes();
    }

    string toString() const {
        string h = (hour < 10 ? "0" : "") + to_string(hour);
        string m = (minute < 10 ? "0" : "") + to_string(minute);
        return h + ":" + m;
    }
};

struct Date {
    int day, month, year;

    Date() : day(1), month(1), year(2024) {}
    Date(int d, int m, int y) : day(d), month(m), year(y) {}
    
    // Check if year is a leap year
    static bool isLeapYear(int y) {
        return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
    }
    
    // Get days in a specific month
    static int getDaysInMonth(int m, int y) {
        static const int daysPerMonth[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
        if (m < 1 || m > 12) return 30;
        int days = daysPerMonth[m - 1];
        if (m == 2 && isLeapYear(y)) days = 29;
        return days;
    }
    
    int getDaysInCurrentMonth() const {
        return getDaysInMonth(month, year);
    }

    int toDays() const {
        // More accurate day calculation
        int totalDays = 0;
        for (int y = 1; y < year; y++) {
            totalDays += isLeapYear(y) ? 366 : 365;
        }
        for (int m = 1; m < month; m++) {
            totalDays += getDaysInMonth(m, year);
        }
        totalDays += day;
        return totalDays;
    }

    Date addDays(int numDays) const {
        Date result = *this;
        result.day += numDays;
        
        // Handle positive days
        while (result.day > result.getDaysInCurrentMonth()) {
            result.day -= result.getDaysInCurrentMonth();
            result.month++;
            if (result.month > 12) {
                result.month = 1;
                result.year++;
            }
        }
        
        // Handle negative days
        while (result.day < 1) {
            result.month--;
            if (result.month < 1) {
                result.month = 12;
                result.year--;
            }
            result.day += result.getDaysInCurrentMonth();
        }
        
        return result;
    }
    
    // Go to next day with proper month/year handling
    void nextDay() {
        day++;
        if (day > getDaysInCurrentMonth()) {
            day = 1;
            month++;
            if (month > 12) {
                month = 1;
                year++;
            }
        }
    }
    
    // Go to previous day with proper month/year handling
    void previousDay() {
        day--;
        if (day < 1) {
            month--;
            if (month < 1) {
                month = 12;
                year--;
            }
            day = getDaysInCurrentMonth();
        }
    }

    bool operator<(const Date& other) const {
        if (year != other.year) return year < other.year;
        if (month != other.month) return month < other.month;
        return day < other.day;
    }

    bool operator<=(const Date& other) const {
        return *this < other || *this == other;
    }
    
    bool operator>(const Date& other) const {
        return !(*this <= other);
    }
    
    bool operator>=(const Date& other) const {
        return !(*this < other);
    }

    bool operator==(const Date& other) const {
        return day == other.day && month == other.month && year == other.year;
    }

    string toString() const {
        return to_string(day) + "/" + to_string(month) + "/" + to_string(year);
    }
};

// Route date range constants (from Routes.txt: 1/12/2024 to 28/12/2024)
const Date MIN_ROUTE_DATE(1, 12, 2024);
const Date MAX_ROUTE_DATE(28, 12, 2024);

// Structure to track arrival time at a port (date + time)
struct DateTime {
    Date date;
    Time time;

    DateTime() {}
    DateTime(Date d, Time t) : date(d), time(t) {}

    bool operator<(const DateTime& other) const {
        if (date.toDays() < other.date.toDays()) return true;
        if (date.toDays() > other.date.toDays()) return false;
        return time < other.time;
    }

    bool operator==(const DateTime& other) const {
        return date == other.date && time.toMinutes() == other.time.toMinutes();
    }

    DateTime addHours(double hours) const {
        DateTime result = *this;
        int totalMinutes = result.time.toMinutes() + (int)(hours * 60);
        int daysToAdd = totalMinutes / (24 * 60);
        totalMinutes = totalMinutes % (24 * 60);
        if (totalMinutes < 0) {
            totalMinutes += 24 * 60;
            daysToAdd--;
        }
        result.time = Time::fromMinutes(totalMinutes);
        result.date = result.date.addDays(daysToAdd);
        return result;
    }

    string toString() const {
        return date.toString() + " " + time.toString();
    }
};

double dateTimeToHours(const DateTime& dt) {
    return dt.date.toDays() * 24.0 + dt.time.toMinutes() / 60.0;
}

string formatHours(double hours) {
    if (hours < 0) hours = 0;
    int whole = static_cast<int>(hours);
    int minutes = static_cast<int>(round((hours - whole) * 60.0));
    if (minutes == 60) {
        whole += 1;
        minutes = 0;
    }
    string h = to_string(whole) + "h";
    string m = minutes < 10 ? "0" + to_string(minutes) : to_string(minutes);
    return h + " " + m + "m";
}

// Route preferences for filtering
struct RoutePreferences {
    DynamicArray<string> preferredCompanies;
    DynamicArray<string> avoidPorts;
    double maxVoyageTime; // Maximum hours for a single voyage
    double maxTotalTime;  // Maximum total journey time
    bool filterByCompany;
    bool filterByPorts;
    bool filterByTime;
    
    // Feature 11: Weather-Aware Route Filtering
    int maxWeatherRisk;     // Maximum acceptable weather risk (0-5)
    bool filterByWeather;
    
    // Feature 18: Cargo Transfer Constraints
    double cargoWeight;          // Cargo weight in tons
    double minTransferTime;      // Minimum hours needed for cargo transfer
    bool filterByCargo;

    RoutePreferences() : maxVoyageTime(0), maxTotalTime(0),
        filterByCompany(false), filterByPorts(false), filterByTime(false),
        maxWeatherRisk(5), filterByWeather(false),
        cargoWeight(0), minTransferTime(2.0), filterByCargo(false) {
    }

    bool isCompanyAllowed(const string& company) const {
        if (!filterByCompany) return true;
        if (preferredCompanies.getSize() == 0) return true;
        for (int i = 0; i < preferredCompanies.getSize(); i++) {
            if (preferredCompanies[i] == company) return true;
        }
        return false;
    }

    bool isPortAllowed(const string& port) const {
        if (!filterByPorts) return true;
        for (int i = 0; i < avoidPorts.getSize(); i++) {
            if (avoidPorts[i] == port) return false;
        }
        return true;
    }

    bool isVoyageTimeAllowed(double hours) const {
        if (!filterByTime) return true;
        return maxVoyageTime == 0 || hours <= maxVoyageTime;
    }
    
    // Feature 11: Weather risk check
    bool isWeatherSafe(int weatherRisk) const {
        if (!filterByWeather) return true;
        return weatherRisk <= maxWeatherRisk;
    }
    
    // Feature 18: Cargo transfer feasibility check
    bool isCargoTransferFeasible(double layoverHours) const {
        if (!filterByCargo) return true;
        // Heavier cargo needs more transfer time
        double requiredTime = minTransferTime;
        if (cargoWeight > 100) requiredTime += 1.0;  // +1h for heavy cargo
        if (cargoWeight > 500) requiredTime += 2.0;  // +2h for very heavy cargo
        if (cargoWeight > 1000) requiredTime += 3.0; // +3h for massive cargo
        return layoverHours >= requiredTime;
    }
};

// ==================== Graph Structures ====================

struct Edge {
    string dest;
    string company;
    double cost;
    Date date;
    Time depart;
    Time arrive;
    int weatherRisk;  // 0-5 scale: 0=calm, 5=severe storm (Feature 11: Weather-Aware)

    Edge() : cost(0), weatherRisk(0) {}
    Edge(const string& d, const string& c, double co, Date dt, Time dep, Time arr, int weather = 0)
        : dest(d), company(c), cost(co), date(dt), depart(dep), arrive(arr), weatherRisk(weather) {
    }
};

struct DockingShip {
    string shipName;
    double arrivalTime; // In hours from reference
    double waitHours;
    double serviceEndTime;

    DockingShip() : arrivalTime(0.0), waitHours(0.0), serviceEndTime(0.0) {}
    DockingShip(const string& name, double time, double wait = 0.0, double endTime = 0.0)
        : shipName(name), arrivalTime(time), waitHours(wait), serviceEndTime(endTime) {}
};

struct DockingEvent {
    string port;
    string shipName;
    DateTime arrival;
    double waitHours;
    DateTime serviceStart;
    DateTime serviceEnd;
    int queuePosition;

    DockingEvent() : waitHours(0.0), queuePosition(0) {}
};

// Enhanced Ship Sprite with detailed cargo ship shape, wake effects, and smooth animation
struct ShipSprite {
    // Sprite state enum for animation control
    enum State { SAILING, DOCKING, DOCKED, DEPARTING };
    State state;
    
    sf::ConvexShape shipHull;       // Main ship hull
    sf::ConvexShape shipBridge;     // Bridge/superstructure
    sf::RectangleShape shipDeck;    // Deck area
    sf::CircleShape wake[12];       // Wake/trail particles
    sf::CircleShape bowWave[4];     // Bow wave effect
    sf::Vector2f wakePositions[12]; // Store wake positions
    int wakeIndex;
    float animationTime;
    sf::Vector2f lastPos;
    
    // Navigation lights
    sf::CircleShape navLightPort;      // Red (left side)
    sf::CircleShape navLightStarboard; // Green (right side)
    sf::CircleShape mastLight;         // White masthead light
    
    // Layover animation state
    bool isDocking;
    float dockingRockAngle;
    float dockingTime;
    float currentSpeed;              // For acceleration/deceleration
    float targetSpeed;
    sf::Clock dockingTimer;          // Timer for docking animations
    
    ShipSprite() : state(SAILING), wakeIndex(0), animationTime(0.0f), lastPos(0, 0),
                   isDocking(false), dockingRockAngle(0.0f), dockingTime(0.0f),
                   currentSpeed(1.0f), targetSpeed(1.0f) {
        // Create detailed cargo ship hull (pointing right)
        shipHull.setPointCount(8);
        shipHull.setPoint(0, sf::Vector2f(25, 0));    // Bow point
        shipHull.setPoint(1, sf::Vector2f(18, -6));   // Front port
        shipHull.setPoint(2, sf::Vector2f(-12, -7)); // Mid port
        shipHull.setPoint(3, sf::Vector2f(-18, -5)); // Stern port
        shipHull.setPoint(4, sf::Vector2f(-20, 0));  // Stern center
        shipHull.setPoint(5, sf::Vector2f(-18, 5));  // Stern starboard
        shipHull.setPoint(6, sf::Vector2f(-12, 7));  // Mid starboard
        shipHull.setPoint(7, sf::Vector2f(18, 6));   // Front starboard
        
        shipHull.setFillColor(sf::Color(60, 80, 100));  // Dark steel blue
        shipHull.setOutlineThickness(2);
        shipHull.setOutlineColor(sf::Color(200, 220, 240));
        
        // Ship bridge/superstructure (cabin)
        shipBridge.setPointCount(6);
        shipBridge.setPoint(0, sf::Vector2f(-2, -5));
        shipBridge.setPoint(1, sf::Vector2f(-2, -9));
        shipBridge.setPoint(2, sf::Vector2f(-8, -9));
        shipBridge.setPoint(3, sf::Vector2f(-10, -7));
        shipBridge.setPoint(4, sf::Vector2f(-10, -5));
        shipBridge.setPoint(5, sf::Vector2f(-2, -5));
        
        shipBridge.setFillColor(sf::Color(220, 230, 240));  // Light gray
        shipBridge.setOutlineThickness(1);
        shipBridge.setOutlineColor(sf::Color(100, 120, 140));
        
        // Deck cargo area
        shipDeck.setSize(sf::Vector2f(20, 8));
        shipDeck.setOrigin(10, 4);
        shipDeck.setFillColor(UITheme::CoralOrange);  // Orange cargo containers
        shipDeck.setOutlineThickness(1);
        shipDeck.setOutlineColor(sf::Color(200, 80, 40));
        
        // Initialize wake particles (water trail behind ship)
        for (int i = 0; i < 12; i++) {
            float size = 5.0f - i * 0.35f;
            if (size < 1.0f) size = 1.0f;
            wake[i].setRadius(size);
            wake[i].setOrigin(size, size);
            int alpha = 180 - i * 14;
            if (alpha < 20) alpha = 20;
            wake[i].setFillColor(sf::Color(180, 220, 255, alpha));
            wakePositions[i] = sf::Vector2f(0, 0);
        }
        
        // Bow wave effect (splash at front)
        for (int i = 0; i < 4; i++) {
            float size = 3.0f - i * 0.5f;
            bowWave[i].setRadius(size);
            bowWave[i].setOrigin(size, size);
            bowWave[i].setFillColor(sf::Color(220, 240, 255, 200 - i * 40));
        }
        
        // Navigation lights setup
        navLightPort.setRadius(2.5f);
        navLightPort.setOrigin(2.5f, 2.5f);
        navLightPort.setFillColor(sf::Color(255, 50, 50, 220));  // Red for port
        
        navLightStarboard.setRadius(2.5f);
        navLightStarboard.setOrigin(2.5f, 2.5f);
        navLightStarboard.setFillColor(sf::Color(50, 255, 50, 220));  // Green for starboard
        
        mastLight.setRadius(2.0f);
        mastLight.setOrigin(2.0f, 2.0f);
        mastLight.setFillColor(sf::Color(255, 255, 200, 240));  // White masthead
    }
    
    void updatePosition(sf::Vector2f pos, sf::Vector2f direction, float deltaTime) {
        animationTime += deltaTime;
        if (isDocking) dockingTime += deltaTime;
        
        // Smooth speed transitions (acceleration/deceleration)
        if (currentSpeed < targetSpeed) {
            currentSpeed += deltaTime * 0.5f;  // Accelerate over ~2 seconds
            if (currentSpeed > targetSpeed) currentSpeed = targetSpeed;
        } else if (currentSpeed > targetSpeed) {
            currentSpeed -= deltaTime * 0.5f;  // Decelerate over ~2 seconds
            if (currentSpeed < targetSpeed) currentSpeed = targetSpeed;
        }
        
        // Calculate rotation angle from direction vector
        float angle = atan2(direction.y, direction.x) * 180.0f / 3.14159265f;
        
        // Apply docking rock animation when docked
        float rockOffset = 0.0f;
        if (isDocking) {
            // Gentle rocking motion side-to-side (using dockingTimer for smooth animation)
            float dockTime = dockingTimer.getElapsedTime().asSeconds();
            dockingRockAngle = sin(dockTime * 2.0f) * 3.0f;  // ±3 degree rock at 2Hz
            rockOffset = sin(dockTime * 1.5f) * 1.5f;        // Slight bob
        } else {
            dockingRockAngle = 0.0f;
        }
        
        // Update hull position and rotation with rock effect
        shipHull.setPosition(pos.x, pos.y + rockOffset);
        shipHull.setRotation(angle + dockingRockAngle);
        
        // Update bridge position (offset from hull center)
        shipBridge.setPosition(pos.x, pos.y + rockOffset);
        shipBridge.setRotation(angle + dockingRockAngle);
        
        // Update deck position
        shipDeck.setPosition(pos.x + direction.x * 3, pos.y + direction.y * 3 + rockOffset);
        shipDeck.setRotation(angle + dockingRockAngle);
        
        // Update navigation lights positions (relative to ship orientation)
        float radAngle = (angle + dockingRockAngle) * 3.14159265f / 180.0f;
        float cosA = cos(radAngle);
        float sinA = sin(radAngle);
        
        // Port light (left side, slightly forward)
        float portOffsetX = 10.0f * cosA - (-6.0f) * sinA;
        float portOffsetY = 10.0f * sinA + (-6.0f) * cosA;
        navLightPort.setPosition(pos.x + portOffsetX, pos.y + portOffsetY + rockOffset);
        
        // Starboard light (right side, slightly forward)
        float starOffsetX = 10.0f * cosA - 6.0f * sinA;
        float starOffsetY = 10.0f * sinA + 6.0f * cosA;
        navLightStarboard.setPosition(pos.x + starOffsetX, pos.y + starOffsetY + rockOffset);
        
        // Masthead light (on bridge)
        float mastOffsetX = -6.0f * cosA;
        float mastOffsetY = -6.0f * sinA;
        mastLight.setPosition(pos.x + mastOffsetX, pos.y + mastOffsetY - 10.0f + rockOffset);
        
        // Navigation light blinking effect (alternating pattern)
        float blinkCycle = fmod(animationTime, 2.0f);
        if (blinkCycle < 1.0f) {
            // Bright phase
            navLightPort.setFillColor(sf::Color(255, 50, 50, 240));
            navLightStarboard.setFillColor(sf::Color(50, 255, 50, 240));
        } else {
            // Dim phase
            navLightPort.setFillColor(sf::Color(255, 50, 50, 100));
            navLightStarboard.setFillColor(sf::Color(50, 255, 50, 100));
        }
        // Masthead light steady with slight pulse
        mastLight.setFillColor(sf::Color(255, 255, 200, (sf::Uint8)(200 + 40 * sin(animationTime * 3.0f))));
        
        // Update wake trail (only when ship is moving significantly)
        float moveDist = sqrt((pos.x - lastPos.x) * (pos.x - lastPos.x) + 
                              (pos.y - lastPos.y) * (pos.y - lastPos.y));
        if (moveDist > 3.0f && !isDocking) {
            // Shift wake positions back
            for (int i = 11; i > 0; i--) {
                wakePositions[i] = wakePositions[i - 1];
            }
            // Add new wake position behind ship
            wakePositions[0] = sf::Vector2f(pos.x - direction.x * 22, 
                                            pos.y - direction.y * 22);
            lastPos = pos;
        }
        
        // Fade out wake when docking
        for (int i = 0; i < 12; i++) {
            wake[i].setPosition(wakePositions[i]);
            if (isDocking) {
                sf::Color wakeColor = wake[i].getFillColor();
                int newAlpha = wakeColor.a - 2;
                if (newAlpha < 0) newAlpha = 0;
                wake[i].setFillColor(sf::Color(wakeColor.r, wakeColor.g, wakeColor.b, newAlpha));
            }
        }
        
        // Update bow wave positions (animated, reduced when docking)
        float waveOffset = sin(animationTime * 8.0f) * 2.0f * (isDocking ? 0.2f : 1.0f);
        for (int i = 0; i < 4; i++) {
            float offset = 20.0f + i * 3.0f + waveOffset * (i % 2 == 0 ? 1 : -1);
            bowWave[i].setPosition(pos.x + direction.x * offset + direction.y * (i - 1.5f) * 2,
                                   pos.y + direction.y * offset - direction.x * (i - 1.5f) * 2 + rockOffset);
            // Fade bow waves when docking
            if (isDocking) {
                sf::Color bowColor = bowWave[i].getFillColor();
                int newAlpha = 50 + 30 * sin(animationTime * 2.0f);
                bowWave[i].setFillColor(sf::Color(bowColor.r, bowColor.g, bowColor.b, newAlpha));
            }
        }
    }
    
    void setDocking(bool docking) {
        isDocking = docking;
        if (docking) {
            state = DOCKED;
            targetSpeed = 0.0f;
            dockingTime = 0.0f;
            dockingTimer.restart();
        } else {
            state = DEPARTING;
            targetSpeed = 1.0f;
        }
    }
    
    void setSailing() {
        state = SAILING;
        isDocking = false;
        targetSpeed = 1.0f;
    }
    
    void setArriving() {
        state = DOCKING;
        targetSpeed = 0.3f;  // Slow down
    }
    
    void draw(sf::RenderWindow& window) {
        // Draw wake trail first (behind everything)
        for (int i = 11; i >= 0; i--) {
            if (wakePositions[i].x != 0 || wakePositions[i].y != 0) {
                window.draw(wake[i]);
            }
        }
        
        // Draw bow waves
        for (int i = 0; i < 4; i++) {
            window.draw(bowWave[i]);
        }
        
        // Draw ship hull
        window.draw(shipHull);
        
        // Draw deck/cargo
        window.draw(shipDeck);
        
        // Draw bridge on top
        window.draw(shipBridge);
        
        // Draw navigation lights (always visible at night, blinking)
        window.draw(navLightPort);
        window.draw(navLightStarboard);
        window.draw(mastLight);
    }
    
    void reset() {
        state = SAILING;
        wakeIndex = 0;
        animationTime = 0.0f;
        lastPos = sf::Vector2f(0, 0);
        isDocking = false;
        dockingRockAngle = 0.0f;
        dockingTime = 0.0f;
        currentSpeed = 1.0f;
        targetSpeed = 1.0f;
        dockingTimer.restart();
        for (int i = 0; i < 12; i++) {
            wakePositions[i] = sf::Vector2f(0, 0);
            // Reset wake alpha
            float size = 5.0f - i * 0.35f;
            if (size < 1.0f) size = 1.0f;
            int alpha = 180 - i * 14;
            if (alpha < 20) alpha = 20;
            wake[i].setFillColor(sf::Color(180, 220, 255, alpha));
        }
    }
};

// Ship simulation states for layover behavior
enum class ShipState {
    SAILING,        // Normal sailing between ports
    ARRIVING,       // Decelerating to dock (2 second transition)
    DOCKED,         // Stationary at port during layover
    DEPARTING,      // Accelerating from port (2 second transition)
    TRANSITIONING   // Connecting leg between different routes (dashed line)
};

// Feature 17: Ship Simulation State for Port-to-Port Animation
struct ShipSimulation {
    ShipSprite sprite;        // Enhanced ship sprite with wake effects
    bool isActive;
    int currentLeg;           // Current leg of the journey (0-indexed)
    float progress;           // Progress along current leg (0.0 - 1.0)
    float speed;              // Animation speed multiplier (default 1.0 = moderate speed)
    sf::Vector2f position;    // Current ship position on map
    string fromPort;          // Current source port
    string toPort;            // Current destination port
    bool isPaused;
    sf::Clock legClock;       // Timer for current leg animation
    sf::Clock frameClock;     // For delta time calculation
    float totalDistance;      // Total distance of current leg
    float elapsedTime;        // Time elapsed on current leg
    
    // Layover state machine
    ShipState state;
    float stateTimer;         // Time in current state
    float layoverDuration;    // How long to stay docked (in seconds, scaled)
    float arrivalDecelTime;   // Deceleration duration
    float departureAccelTime; // Acceleration duration
    
    // Layover info for display
    string currentPortName;
    double waitingHours;
    double serviceHours;
    DateTime arrivalTime;
    DateTime departureTime;
    
    // Visual indicators
    float currentSpeedKnots;  // Display speed in knots
    float distanceRemaining;  // Distance to next port (nm)
    float etaMinutes;         // ETA to next port
    int totalLegs;            // Total legs in journey
    
    ShipSimulation() : isActive(false), currentLeg(0), progress(0.0f), 
                       speed(1.0f), position(0, 0), isPaused(false),
                       totalDistance(0.0f), elapsedTime(0.0f),
                       state(ShipState::SAILING), stateTimer(0.0f),
                       layoverDuration(3.0f), arrivalDecelTime(2.0f), departureAccelTime(2.0f),
                       waitingHours(0), serviceHours(0),
                       currentSpeedKnots(18.0f), distanceRemaining(0), etaMinutes(0), totalLegs(1) {}
    
    // Smooth easing function for natural acceleration/deceleration
    float easeInOutCubic(float t) {
        if (t < 0.5f) {
            return 4.0f * t * t * t;
        } else {
            float f = (2.0f * t) - 2.0f;
            return 0.5f * f * f * f + 1.0f;
        }
    }
    
    void start() {
        isActive = true;
        currentLeg = 0;
        progress = 0.0f;
        isPaused = false;
        elapsedTime = 0.0f;
        totalDistance = 0.0f;
        state = ShipState::DEPARTING;  // Start with departure animation
        stateTimer = 0.0f;
        legClock.restart();
        frameClock.restart();
        sprite.reset();  // Reset wake trail
        sprite.setDocking(false);
    }
    
    void stop() {
        isActive = false;
        currentLeg = 0;
        progress = 0.0f;
        elapsedTime = 0.0f;
        state = ShipState::SAILING;
        stateTimer = 0.0f;
        sprite.reset();
        sprite.setDocking(false);
    }
    
    void togglePause() {
        isPaused = !isPaused;
        if (!isPaused) {
            legClock.restart();
            frameClock.restart();
        }
    }
    
    void setSpeed(float newSpeed) {
        speed = newSpeed;
        if (speed < 0.25f) speed = 0.25f;
        if (speed > 4.0f) speed = 4.0f;
    }
    
    // Begin arrival deceleration
    void beginArrival() {
        state = ShipState::ARRIVING;
        stateTimer = 0.0f;
        sprite.targetSpeed = 0.0f;
    }
    
    // Begin docking at port
    void beginDocking(const string& portName, double waitHrs, double svcHrs, 
                      const DateTime& arrTime, const DateTime& depTime) {
        state = ShipState::DOCKED;
        stateTimer = 0.0f;
        sprite.setDocking(true);
        currentPortName = portName;
        waitingHours = waitHrs;
        serviceHours = svcHrs;
        arrivalTime = arrTime;
        departureTime = depTime;
        // Scale layover duration based on actual time (1 hour = 0.5 seconds of animation)
        layoverDuration = min(8.0f, max(2.0f, (float)(waitHrs + svcHrs) * 0.3f));
    }
    
    // Begin departure acceleration
    void beginDeparture() {
        state = ShipState::DEPARTING;
        stateTimer = 0.0f;
        sprite.setDocking(false);
        sprite.targetSpeed = 1.0f;
    }
    
    // Begin transition between disconnected legs
    void beginTransition() {
        state = ShipState::TRANSITIONING;
        stateTimer = 0.0f;
    }
    
    // Return to normal sailing
    void beginSailing() {
        state = ShipState::SAILING;
        stateTimer = 0.0f;
        sprite.setDocking(false);
    }
    
    // Check if currently in layover
    bool isInLayover() const {
        return state == ShipState::ARRIVING || state == ShipState::DOCKED || 
               state == ShipState::DEPARTING;
    }
    
    // Get state name for display
    string getStateName() const {
        switch (state) {
            case ShipState::SAILING: return "SAILING";
            case ShipState::ARRIVING: return "ARRIVING";
            case ShipState::DOCKED: return "DOCKED";
            case ShipState::DEPARTING: return "DEPARTING";
            case ShipState::TRANSITIONING: return "TRANSITION";
            default: return "UNKNOWN";
        }
    }
    
    void update(float deltaTime, const sf::Vector2f& from, const sf::Vector2f& to) {
        if (!isActive || isPaused) return;
        
        // Get actual delta time for sprite animation
        float actualDelta = frameClock.restart().asSeconds();
        stateTimer += actualDelta;
        
        // Calculate distance for this leg
        float dx = to.x - from.x;
        float dy = to.y - from.y;
        float distance = sqrt(dx * dx + dy * dy);
        totalDistance = distance;
        
        // Calculate direction for sprite rotation
        sf::Vector2f direction(dx, dy);
        float len = sqrt(direction.x * direction.x + direction.y * direction.y);
        if (len > 0.1f) {
            direction.x /= len;
            direction.y /= len;
        }
        
        // State machine for layover behavior
        switch (state) {
            case ShipState::DEPARTING: {
                // Accelerating from port (2 seconds)
                float accelProgress = min(1.0f, stateTimer / departureAccelTime);
                sprite.currentSpeed = easeInOutCubic(accelProgress);
                
                if (stateTimer >= departureAccelTime) {
                    beginSailing();
                    legClock.restart();
                }
                
                // Don't move much during acceleration
                float rawProgress = legClock.getElapsedTime().asSeconds() * speed * 0.3f;
                progress = min(0.1f, rawProgress);
                break;
            }
            
            case ShipState::SAILING: {
                // Normal sailing - use easing for natural movement
                float baseDuration = 3.5f;
                float legDuration = baseDuration / speed;
                
                // Scale duration by distance
                if (distance > 100.0f) {
                    legDuration *= (distance / 150.0f);
                }
                
                float rawProgress = legClock.getElapsedTime().asSeconds() / legDuration;
                
                // Start arriving phase when approaching destination
                if (rawProgress >= 0.85f && state == ShipState::SAILING) {
                    beginArrival();
                }
                
                progress = easeInOutCubic(min(rawProgress, 0.85f));
                
                // Calculate visual indicators
                currentSpeedKnots = 18.0f * speed * sprite.currentSpeed;
                distanceRemaining = distance * (1.0f - progress) * 0.05f; // Convert to nm
                etaMinutes = (legDuration - legClock.getElapsedTime().asSeconds()) * 60.0f / speed;
                break;
            }
            
            case ShipState::ARRIVING: {
                // Decelerating to dock (2 seconds)
                float decelProgress = min(1.0f, stateTimer / arrivalDecelTime);
                sprite.currentSpeed = 1.0f - easeInOutCubic(decelProgress);
                
                // Continue moving toward destination during deceleration
                float baseDuration = 3.5f;
                float legDuration = baseDuration / speed;
                if (distance > 100.0f) {
                    legDuration *= (distance / 150.0f);
                }
                float rawProgress = legClock.getElapsedTime().asSeconds() / legDuration;
                progress = easeInOutCubic(min(rawProgress, 1.0f));
                
                currentSpeedKnots = 18.0f * speed * sprite.currentSpeed;
                
                if (progress >= 0.99f) {
                    progress = 1.0f;
                    // Will trigger docking in main loop when leg completes
                }
                break;
            }
            
            case ShipState::DOCKED: {
                // Stationary at port - sprite handles rocking animation
                progress = 1.0f;
                position = to;  // Ensure we're exactly at destination
                currentSpeedKnots = 0.0f;
                
                // Check if layover complete
                if (stateTimer >= layoverDuration) {
                    // Ready to depart - handled by main loop
                }
                break;
            }
            
            case ShipState::TRANSITIONING: {
                // Slower movement along transition line
                float transitionSpeed = 0.5f;  // Half speed for transitions
                float rawProgress = stateTimer / (3.0f / speed);
                progress = min(1.0f, rawProgress);
                
                sprite.currentSpeed = transitionSpeed;
                currentSpeedKnots = 8.0f * speed;  // Slower during transition
                break;
            }
        }
        
        // Interpolate position with eased progress
        position.x = from.x + dx * progress;
        position.y = from.y + dy * progress;
        
        // Update sprite with position and direction
        sprite.updatePosition(position, direction, actualDelta);
    }
    
    // Get layover progress (0-1) for timer display
    float getLayoverProgress() const {
        if (state != ShipState::DOCKED) return 0.0f;
        return min(1.0f, stateTimer / layoverDuration);
    }
    
    // Get remaining layover time in seconds
    float getRemainingLayoverTime() const {
        if (state != ShipState::DOCKED) return 0.0f;
        return max(0.0f, layoverDuration - stateTimer);
    }
    
    bool advanceToNextLeg(int numLegs) {
        if (currentLeg < numLegs - 1) {
            currentLeg++;
            progress = 0.0f;
            elapsedTime = 0.0f;
            totalLegs = numLegs;
            legClock.restart();
            beginDeparture();  // Start with departure animation for next leg
            return true;
        }
        return false; // Journey complete
    }
    
    // Update total legs count
    void setTotalLegs(int legs) {
        totalLegs = legs;
    }
};

struct Vertex {
    string name;
    double dockChargePerDay;
    Queue<DockingShip> dockQueue;
    int dockSlots;
    sf::Vector2f pos;
    DynamicArray<Edge> edges;

    Vertex() : dockChargePerDay(0), dockSlots(2), pos(0, 0) {}
};

// ==================== Graph Class ====================

class Graph {
private:
    HashMap<Vertex> vertices;

public:
    struct PathInfo {
        double totalCost;
        double totalTime;
        double totalLayoverCharges;
        LinkedList<string> path;
        LinkedList<Edge> edges;
        LinkedList<DateTime> arrivalTimes; // Arrival time at each port
        LinkedList<double> layoverTimes;   // Layover time at each port

        PathInfo() : totalCost(0), totalTime(0), totalLayoverCharges(0) {}
    };

    void addVertex(const string& name, double charge, sf::Vector2f pos = sf::Vector2f(0, 0)) {
        if (!vertices.contains(name)) {
            Vertex v;
            v.name = name;
            v.dockChargePerDay = charge;
            v.pos = pos;
            vertices.insert(name, v);
        }
    }

    void addEdge(const string& src, const string& dest, const string& company,
        double cost, Date date, Time depart, Time arrive, int weatherRisk = 0) {
        if (vertices.contains(src)) {
            Edge e(dest, company, cost, date, depart, arrive, weatherRisk);
            vertices.get(src).edges.push_back(e);
        }
    }

    bool hasVertex(const string& name) const {
        return vertices.contains(name);
    }

    Vertex& getVertex(const string& name) {
        return vertices.get(name);
    }

    const Vertex& getVertex(const string& name) const {
        return vertices.get(name);
    }

    DynamicArray<string> getAllPorts() const {
        return vertices.keys();
    }
    
    // Count total number of routes (edges) in the graph
    int countRoutes() const {
        int count = 0;
        DynamicArray<string> ports = getAllPorts();
        for (int i = 0; i < ports.getSize(); i++) {
            if (vertices.contains(ports[i])) {
                count += vertices.get(ports[i]).edges.getSize();
            }
        }
        return count;
    }
    
    // Count routes with weather risk >= threshold
    int countStormyRoutes(int threshold = 4) const {
        int count = 0;
        DynamicArray<string> ports = getAllPorts();
        for (int i = 0; i < ports.getSize(); i++) {
            if (vertices.contains(ports[i])) {
                const Vertex& v = vertices.get(ports[i]);
                for (int e = 0; e < v.edges.getSize(); e++) {
                    if (v.edges[e].weatherRisk >= threshold) count++;
                }
            }
        }
        return count;
    }

    // Compute duration in hours between two times, accounting for next-day arrival
    double computeDuration(const Time& depart, const Time& arrive) const {
        int depMin = depart.toMinutes();
        int arrMin = arrive.toMinutes();
        if (arrMin < depMin) {
            arrMin += 24 * 60; // Next day
        }
        return (arrMin - depMin) / 60.0;
    }

    // Compute arrival DateTime from departure DateTime and voyage duration
    DateTime computeArrival(const DateTime& depart, const Time& arriveTime) const {
        double duration = computeDuration(depart.time, arriveTime);
        DateTime arrival = depart.addHours(duration);
        arrival.time = arriveTime;
        return arrival;
    }

    // Check if a connecting route is feasible (arrival before next departure)
    bool isConnectionFeasible(const DateTime& arrivalAtPort, const Edge& nextEdge) const {
        DateTime nextDeparture(nextEdge.date, nextEdge.depart);
        return arrivalAtPort < nextDeparture || arrivalAtPort == nextDeparture;
    }

    // Calculate layover time in hours
    double calculateLayover(const DateTime& arrival, const Edge& nextEdge) const {
        DateTime nextDeparture(nextEdge.date, nextEdge.depart);
        if (nextDeparture < arrival) {
            // Next departure is on a later date
            int daysDiff = nextDeparture.date.toDays() - arrival.date.toDays();
            int timeDiff = nextDeparture.time.toMinutes() - arrival.time.toMinutes();
            return daysDiff * 24.0 + timeDiff / 60.0;
        }
        else {
            int timeDiff = nextDeparture.time.toMinutes() - arrival.time.toMinutes();
            if (timeDiff < 0) {
                timeDiff += 24 * 60; // Next day
            }
            return timeDiff / 60.0;
        }
    }

    // Calculate port charges for layover exceeding 12 hours
    double calculatePortCharges(const string& port, double layoverHours) const {
        if (layoverHours <= 12.0) return 0.0;
        if (!hasVertex(port)) return 0.0;

        double days = layoverHours / 24.0;
        double chargePerDay = getVertex(port).dockChargePerDay;
        return days * chargePerDay;
    }

    void clearDockQueues() {
        DynamicArray<string> keys = getAllPorts();
        for (int i = 0; i < keys.getSize(); i++) {
            if (!vertices.contains(keys[i])) continue;
            vertices.get(keys[i]).dockQueue.clear();
        }
    }

    DynamicArray<DockingEvent> simulateDocking(const PathInfo& pathInfo, const string& shipLabel) {
        DynamicArray<DockingEvent> events;
        if (pathInfo.path.isEmpty()) {
            return events;
        }

        clearDockQueues();
        HashMap<DynamicArray<double>> slotAvailability;

        LinkedListNode<string>* portNode = pathInfo.path.getHead();
        LinkedListNode<DateTime>* arrivalNode = pathInfo.arrivalTimes.getHead();
        LinkedListNode<double>* layoverNode = pathInfo.layoverTimes.getHead();
        int legIndex = 0;

        while (portNode && arrivalNode) {
            string port = portNode->data;
            DateTime arrival = arrivalNode->data;
            double layoverHours = layoverNode ? layoverNode->data : 6.0;
            if (layoverHours <= 0) layoverHours = 4.0;

            double arrivalHours = dateTimeToHours(arrival);

            if (!slotAvailability.contains(port)) {
                DynamicArray<double> slots;
                int slotCount = hasVertex(port) ? getVertex(port).dockSlots : 1;
                if (slotCount <= 0) slotCount = 1;
                for (int s = 0; s < slotCount; s++) {
                    slots.push_back(arrivalHours);
                }
                slotAvailability.insert(port, slots);
            }

            DynamicArray<double>& slots = slotAvailability.get(port);
            int bestSlot = 0;
            double earliest = slots[0];
            for (int s = 1; s < slots.getSize(); s++) {
                if (slots[s] < earliest) {
                    earliest = slots[s];
                    bestSlot = s;
                }
            }

            double wait = 0.0;
            if (earliest > arrivalHours) {
                wait = earliest - arrivalHours;
            }

            int queuePos = 0;
            for (int s = 0; s < slots.getSize(); s++) {
                if (slots[s] > arrivalHours) queuePos++;
            }

            DateTime serviceStartTime = arrival.addHours(wait);
            DateTime serviceEndTime = serviceStartTime.addHours(layoverHours);
            double serviceEndHours = dateTimeToHours(serviceEndTime);
            slots[bestSlot] = serviceEndHours;

            DockingEvent event;
            event.port = port;
            event.shipName = shipLabel.empty() ? ("Leg " + to_string(legIndex + 1)) : shipLabel;
            event.arrival = arrival;
            event.waitHours = wait;
            event.serviceStart = serviceStartTime;
            event.serviceEnd = serviceEndTime;
            event.queuePosition = queuePos;
            events.push_back(event);

            if (hasVertex(port)) {
                Vertex& vertex = getVertex(port);
                vertex.dockQueue.enqueue(DockingShip(event.shipName, dateTimeToHours(serviceStartTime), wait, serviceEndHours));
            }

            portNode = portNode->next;
            arrivalNode = arrivalNode->next;
            if (layoverNode) {
                layoverNode = layoverNode->next;
            }
            legIndex++;
        }

        return events;
    }

    PathInfo dijkstra(const string& start, const string& end, const Date& preferredDate,
        DynamicArray<string>* visitedOrder = nullptr,
        const RoutePreferences* prefs = nullptr) {
        PathInfo result;

        if (!hasVertex(start) || !hasVertex(end)) {
            cout << "DEBUG: Port validation failed - start exists: " << hasVertex(start) 
                 << ", end exists: " << hasVertex(end) << endl;
            return result;
        }

        if (prefs && !prefs->isPortAllowed(start)) {
            cout << "DEBUG: Start port not allowed by preferences" << endl;
            return result;
        }
        if (prefs && !prefs->isPortAllowed(end)) {
            cout << "DEBUG: End port not allowed by preferences" << endl;
            return result;
        }
        
        cout << "DEBUG: Starting Dijkstra from " << start << " to " << end << endl;

        HashMap<double> dist;
        HashMap<string> prev;
        HashMap<Edge> prevEdge;
        HashMap<DateTime> arrivalTime; // Track arrival time at each port
        HashMap<bool> visited;

        DynamicArray<string> allPorts = getAllPorts();
        for (int i = 0; i < allPorts.getSize(); i++) {
            dist.insert(allPorts[i], numeric_limits<double>::infinity());
            visited.insert(allPorts[i], false);
            prev.insert(allPorts[i], "");
            arrivalTime.insert(allPorts[i], DateTime(preferredDate, Time(0, 0)));
        }

        dist.get(start) = 0;
        arrivalTime.get(start) = DateTime(preferredDate, Time(0, 0));

        PriorityQueue<string> pq;
        pq.push(start, 0);
        int iterations = 0;
        const int MAX_ITERATIONS = 10000; // Safety limit

        while (!pq.empty() && iterations < MAX_ITERATIONS) {
            iterations++;
            string u = pq.pop();

            // Safe check for visited status
            if (!visited.contains(u)) {
                visited.insert(u, false);
            }
            if (visited.get(u)) continue;
            visited.get(u) = true;

            if (visitedOrder) {
                visitedOrder->push_back(u);
            }

            if (u == end) {
                cout << "DEBUG: Reached destination after " << iterations << " iterations" << endl;
                break;
            }

            // Safe access to arrival time and vertex
            if (!arrivalTime.contains(u)) {
                arrivalTime.insert(u, DateTime(preferredDate, Time(0, 0)));
            }
            DateTime currentArrival = arrivalTime.get(u);
            
            if (!hasVertex(u)) {
                cout << "DEBUG: Warning - vertex " << u << " not found, skipping" << endl;
                continue;
            }
            Vertex& vertex = getVertex(u);

            int edgesChecked = 0;
            int edgesAccepted = 0;
            for (int i = 0; i < vertex.edges.getSize(); i++) {
                Edge& edge = vertex.edges[i];
                string v = edge.dest;
                edgesChecked++;

                // Apply preferences
                if (prefs) {
                    if (!prefs->isPortAllowed(v)) continue;
                    if (!prefs->isCompanyAllowed(edge.company)) continue;
                    // Feature 11: Weather-Aware Route Filtering
                    if (!prefs->isWeatherSafe(edge.weatherRisk)) continue;
                }

                // Date filtering: RELAXED - accept routes within a 30-day window
                // This ensures routes can be found across different date ranges
                bool isFirstHop = (u == start);
                int dateDiff = edge.date.toDays() - (isFirstHop ? preferredDate.toDays() : currentArrival.date.toDays());
                
                // Allow routes from 7 days before to 30 days after
                // This handles cases where route dates don't exactly match user's preferred date
                if (dateDiff < -7 || dateDiff > 30) {
                    continue; // Route too far from current timeline
                }
                edgesAccepted++;

                // Check voyage time limit
                double voyageDuration = computeDuration(edge.depart, edge.arrive);
                if (prefs && !prefs->isVoyageTimeAllowed(voyageDuration)) continue;

                // Check connection feasibility
                DateTime edgeDeparture(edge.date, edge.depart);
                // For first hop, we can depart at any time on or after the preferred date
                if (u == start) {
                    // First hop: departure must be on or after preferred date
                    DateTime preferredDateTime(preferredDate, Time(0, 0));
                    if (edgeDeparture < preferredDateTime) {
                        // If route date is same as preferred date but time is earlier, adjust to preferred date start
                        if (edge.date == preferredDate) {
                            edgeDeparture = preferredDateTime;
                        } else {
                            continue; // Route already left
                        }
                    }
                } else {
                    // Subsequent hops: departure must be after arrival
                    // Allow routes on same date if departure time is after arrival time
                    if (edge.date == currentArrival.date) {
                        // Same date: check if departure time is after arrival time
                        if (edge.depart < currentArrival.time) {
                            // Departure time is before arrival, can't use this route today
                            // Try next day
                        edgeDeparture.date = edge.date.addDays(1);
                    }
                        // Otherwise, edgeDeparture is already correct
                    } else if (edge.date.toDays() < currentArrival.date.toDays()) {
                        // Route date is before arrival date, can't use it
                        continue;
                    }
                    // If edge.date is after currentArrival.date, edgeDeparture is already correct
                }

                // Calculate arrival at destination
                DateTime newArrival = computeArrival(edgeDeparture, edge.arrive);

                // Calculate cost including voyage cost and potential layover charges
                double layover = calculateLayover(currentArrival, edge);
                
                // Feature 18: Check cargo transfer feasibility
                if (prefs && !prefs->isCargoTransferFeasible(layover)) continue;
                
                double portCharges = calculatePortCharges(u, layover);
                double edgeCost = edge.cost + portCharges;
                
                // Safe access to current distance
                if (!dist.contains(u)) {
                    dist.insert(u, numeric_limits<double>::infinity());
                }
                double newDist = dist.get(u) + edgeCost;

                // Safe access to distance
                if (!dist.contains(v)) {
                    dist.insert(v, numeric_limits<double>::infinity());
                }

                if (newDist < dist.get(v)) {
                    dist.get(v) = newDist;
                    if (!prev.contains(v)) {
                        prev.insert(v, "");
                    }
                    prev.get(v) = u;
                    prevEdge.insert(v, edge);
                    arrivalTime.insert(v, newArrival);
                    pq.push(v, newDist);
                }
            }
            
            // Debug output for first few iterations
            if (iterations <= 3) {
                cout << "DEBUG: Port " << u << " - checked " << edgesChecked 
                     << " edges, accepted " << edgesAccepted << " edges" << endl;
            }
        }

        // Reconstruct path
        // Check if path exists: either we reached the end (distance is finite), or start == end (same port)
        if (!dist.contains(end)) {
            cout << "DEBUG: End port not reached, no path found" << endl;
            return result;
        }
        
        double endDist = dist.get(end);
        bool pathFound = (endDist < numeric_limits<double>::infinity()) || (end == start);
        
        cout << "DEBUG: Path reconstruction - end distance: " << endDist 
             << ", path found: " << (pathFound ? "YES" : "NO") << endl;
        
        if (pathFound) {
            DynamicArray<string> pathArray;
            DynamicArray<Edge> edgeArray;
            DynamicArray<DateTime> arrivalArray;
            string curr = end;
            int pathLength = 0;
            const int MAX_PATH_LENGTH = 1000; // Safety limit

            while (curr != "" && pathLength < MAX_PATH_LENGTH) {
                pathLength++;
                pathArray.push_back(curr);
                if (arrivalTime.contains(curr)) {
                arrivalArray.push_back(arrivalTime.get(curr));
                } else {
                    arrivalArray.push_back(DateTime(preferredDate, Time(0, 0)));
                }
                if (prev.contains(curr) && prev.get(curr) != "") {
                    if (prevEdge.contains(curr)) {
                    edgeArray.push_back(prevEdge.get(curr));
                }
                }
                if (prev.contains(curr)) {
                curr = prev.get(curr);
                } else {
                    break;
                }
            }
            
            if (pathLength >= MAX_PATH_LENGTH) {
                cout << "DEBUG: Warning - path reconstruction hit safety limit" << endl;
            }

            // Reverse path
            for (int i = pathArray.getSize() - 1; i >= 0; i--) {
                result.path.append(pathArray[i]);
            }
            for (int i = arrivalArray.getSize() - 1; i >= 0; i--) {
                result.arrivalTimes.append(arrivalArray[i]);
            }

            // Calculate costs, times, and layovers
            // Note: arrays are in reverse order (destination to origin)
            for (int i = edgeArray.getSize() - 1; i >= 0; i--) {
                result.edges.append(edgeArray[i]);
                result.totalCost += edgeArray[i].cost;
                result.totalTime += computeDuration(edgeArray[i].depart, edgeArray[i].arrive);

                // Calculate layover at the port before this edge
                // The layover is at pathArray[i+1] (the port we arrive at before taking edgeArray[i])
                if (i > 0) {
                    // We arrived at pathArray[i] at arrivalArray[i], and need to take edgeArray[i-1] next
                    // But we're going backwards, so we need to look ahead
                    DateTime arrivalAtPort = arrivalArray[i];
                    Edge nextEdge = edgeArray[i - 1];
                    double layover = calculateLayover(arrivalAtPort, nextEdge);
                    result.layoverTimes.append(layover);
                    result.totalLayoverCharges += calculatePortCharges(pathArray[i], layover);
                }
                else {
                    // First edge (from origin), no layover
                    result.layoverTimes.append(0.0);
                }
            }

            result.totalCost += result.totalLayoverCharges;
        }

        return result;
    }

    // A* algorithm (minimize time with heuristic)
    PathInfo aStar(const string& start, const string& end, const Date& preferredDate,
        DynamicArray<string>* visitedOrder = nullptr,
        const RoutePreferences* prefs = nullptr) {
        PathInfo result;

        if (!hasVertex(start) || !hasVertex(end)) {
            return result;
        }

        if (prefs && !prefs->isPortAllowed(start)) return result;
        if (prefs && !prefs->isPortAllowed(end)) return result;

        // Heuristic: Euclidean distance / average speed (for time estimation)
        auto heuristic = [&](const string& from, const string& to) -> double {
            if (!hasVertex(from) || !hasVertex(to)) {
                return 0.0; // Return 0 if vertices don't exist (admissible)
            }
            sf::Vector2f p1 = getVertex(from).pos;
            sf::Vector2f p2 = getVertex(to).pos;
            // Check if coordinates are initialized (not both 0,0)
            if ((p1.x == 0 && p1.y == 0) || (p2.x == 0 && p2.y == 0)) {
                return 0.0; // Return 0 if coordinates not initialized (admissible)
            }
            float dx = p2.x - p1.x;
            float dy = p2.y - p1.y;
            float dist = sqrt(dx * dx + dy * dy);
            if (dist < 0.001f) dist = 0.001f; // Avoid division by zero
            return dist / 50.0; // Arbitrary scaling for time
            };

        HashMap<double> gScore;
        HashMap<double> fScore;
        HashMap<string> prev;
        HashMap<Edge> prevEdge;
        HashMap<DateTime> arrivalTime;
        HashMap<bool> visited;

        DynamicArray<string> allPorts = getAllPorts();
        for (int i = 0; i < allPorts.getSize(); i++) {
            gScore.insert(allPorts[i], numeric_limits<double>::infinity());
            fScore.insert(allPorts[i], numeric_limits<double>::infinity());
            visited.insert(allPorts[i], false);
            prev.insert(allPorts[i], "");
            arrivalTime.insert(allPorts[i], DateTime(preferredDate, Time(0, 0)));
        }

        gScore.get(start) = 0;
        arrivalTime.get(start) = DateTime(preferredDate, Time(0, 0));
        fScore.get(start) = heuristic(start, end);

        PriorityQueue<string> pq;
        pq.push(start, fScore.get(start));

        while (!pq.empty()) {
            string u = pq.pop();

            // Safe check for visited status
            if (!visited.contains(u)) {
                visited.insert(u, false);
            }
            if (visited.get(u)) continue;
            visited.get(u) = true;

            if (visitedOrder) {
                visitedOrder->push_back(u);
            }

            if (u == end) break;

            // Safe access to arrival time and vertex
            if (!arrivalTime.contains(u)) {
                arrivalTime.insert(u, DateTime(preferredDate, Time(0, 0)));
            }
            DateTime currentArrival = arrivalTime.get(u);
            
            if (!hasVertex(u)) {
                continue;
            }
            Vertex& vertex = getVertex(u);

            for (int i = 0; i < vertex.edges.getSize(); i++) {
                Edge& edge = vertex.edges[i];
                string v = edge.dest;

                // Apply preferences
                if (prefs) {
                    if (!prefs->isPortAllowed(v)) continue;
                    if (!prefs->isCompanyAllowed(edge.company)) continue;
                    // Feature 11: Weather-Aware Route Filtering
                    if (!prefs->isWeatherSafe(edge.weatherRisk)) continue;
                }

                // Date filtering: RELAXED - accept routes within a 30-day window
                // This ensures routes can be found across different date ranges
                bool isFirstHop = (u == start);
                int dateDiff = edge.date.toDays() - (isFirstHop ? preferredDate.toDays() : currentArrival.date.toDays());
                
                // Allow routes from 7 days before to 30 days after
                if (dateDiff < -7 || dateDiff > 30) {
                    continue; // Route too far from current timeline
                }

                // Check voyage time limit
                double voyageDuration = computeDuration(edge.depart, edge.arrive);
                if (prefs && !prefs->isVoyageTimeAllowed(voyageDuration)) continue;

                // Check connection feasibility
                DateTime edgeDeparture(edge.date, edge.depart);
                // For first hop, we can depart at any time on or after the preferred date
                if (u == start) {
                    // First hop: departure must be on or after preferred date
                    DateTime preferredDateTime(preferredDate, Time(0, 0));
                    if (edgeDeparture < preferredDateTime) {
                        // If route date is same as preferred date but time is earlier, adjust to preferred date start
                        if (edge.date == preferredDate) {
                            edgeDeparture = preferredDateTime;
                        } else {
                            continue; // Route already left
                        }
                    }
                } else {
                    // Subsequent hops: departure must be after arrival
                    // Allow routes on same date if departure time is after arrival time
                    if (edge.date == currentArrival.date) {
                        // Same date: check if departure time is after arrival time
                        if (edge.depart < currentArrival.time) {
                            // Departure time is before arrival, can't use this route today
                            // Try next day
                        edgeDeparture.date = edge.date.addDays(1);
                    }
                        // Otherwise, edgeDeparture is already correct
                    } else if (edge.date.toDays() < currentArrival.date.toDays()) {
                        // Route date is before arrival date, can't use it
                        continue;
                    }
                    // If edge.date is after currentArrival.date, edgeDeparture is already correct
                }

                DateTime newArrival = computeArrival(edgeDeparture, edge.arrive);
                double layover = calculateLayover(currentArrival, edge);
                
                // Feature 18: Check cargo transfer feasibility
                if (prefs && !prefs->isCargoTransferFeasible(layover)) continue;
                
                double duration = voyageDuration + layover; // Total time including layover
                // Safe access to gScore
                if (!gScore.contains(u)) {
                    gScore.insert(u, numeric_limits<double>::infinity());
                }
                double tentativeG = gScore.get(u) + duration;

                // Safe access to gScore
                if (!gScore.contains(v)) {
                    gScore.insert(v, numeric_limits<double>::infinity());
                }
                if (!fScore.contains(v)) {
                    fScore.insert(v, numeric_limits<double>::infinity());
                }

                if (tentativeG < gScore.get(v)) {
                    gScore.get(v) = tentativeG;
                    fScore.get(v) = tentativeG + heuristic(v, end);
                    if (!prev.contains(v)) {
                        prev.insert(v, "");
                    }
                    prev.get(v) = u;
                    prevEdge.insert(v, edge);
                    arrivalTime.insert(v, newArrival);
                    pq.push(v, fScore.get(v));
                }
            }
        }

        // Reconstruct path
        // Check if path exists: either we reached the end (gScore is finite), or start == end (same port)
        if (!gScore.contains(end)) {
            cout << "DEBUG: End port not reached in A*, no path found" << endl;
            return result;
        }
        
        if (gScore.get(end) < numeric_limits<double>::infinity() || end == start) {
            DynamicArray<string> pathArray;
            DynamicArray<Edge> edgeArray;
            DynamicArray<DateTime> arrivalArray;
            string curr = end;
            int pathLength = 0;
            const int MAX_PATH_LENGTH = 1000; // Safety limit

            while (curr != "" && pathLength < MAX_PATH_LENGTH) {
                pathLength++;
                pathArray.push_back(curr);
                if (arrivalTime.contains(curr)) {
                arrivalArray.push_back(arrivalTime.get(curr));
                } else {
                    arrivalArray.push_back(DateTime(preferredDate, Time(0, 0)));
                }
                if (prev.contains(curr) && prev.get(curr) != "") {
                    if (prevEdge.contains(curr)) {
                    edgeArray.push_back(prevEdge.get(curr));
                }
                }
                if (prev.contains(curr)) {
                curr = prev.get(curr);
                } else {
                    break;
                }
            }
            
            if (pathLength >= MAX_PATH_LENGTH) {
                cout << "DEBUG: Warning - A* path reconstruction hit safety limit" << endl;
            }

            for (int i = pathArray.getSize() - 1; i >= 0; i--) {
                result.path.append(pathArray[i]);
            }
            for (int i = arrivalArray.getSize() - 1; i >= 0; i--) {
                result.arrivalTimes.append(arrivalArray[i]);
            }

            for (int i = edgeArray.getSize() - 1; i >= 0; i--) {
                result.edges.append(edgeArray[i]);
                result.totalCost += edgeArray[i].cost;
                result.totalTime += computeDuration(edgeArray[i].depart, edgeArray[i].arrive);

                // Calculate layover at the port before this edge
                if (i > 0) {
                    DateTime arrivalAtPort = arrivalArray[i];
                    Edge nextEdge = edgeArray[i - 1];
                    double layover = calculateLayover(arrivalAtPort, nextEdge);
                    result.layoverTimes.append(layover);
                    result.totalLayoverCharges += calculatePortCharges(pathArray[i], layover);
                }
                else {
                    result.layoverTimes.append(0.0);
                }
            }

            result.totalCost += result.totalLayoverCharges;
        }

        return result;
    }

    // Feature 15: Bidirectional Search Optimization
    // Explores from both source and destination simultaneously for faster pathfinding
    PathInfo bidirectionalSearch(const string& start, const string& end, const Date& preferredDate,
        DynamicArray<string>* visitedOrder = nullptr,
        const RoutePreferences* prefs = nullptr) {
        PathInfo result;

        if (!hasVertex(start) || !hasVertex(end)) {
            cout << "DEBUG: Bidirectional - Port validation failed" << endl;
            return result;
        }

        if (start == end) {
            result.path.append(start);
            result.arrivalTimes.append(DateTime(preferredDate, Time(0, 0)));
            return result;
        }

        if (prefs && (!prefs->isPortAllowed(start) || !prefs->isPortAllowed(end))) {
            cout << "DEBUG: Bidirectional - Port not allowed by preferences" << endl;
            return result;
        }

        cout << "DEBUG: Starting Bidirectional Search from " << start << " to " << end << endl;

        // Forward search data structures (from start)
        HashMap<double> distForward;
        HashMap<string> prevForward;
        HashMap<Edge> prevEdgeForward;
        HashMap<DateTime> arrivalTimeForward;
        HashMap<bool> visitedForward;

        // Backward search data structures (from end)
        HashMap<double> distBackward;
        HashMap<string> prevBackward;
        HashMap<Edge> prevEdgeBackward;
        HashMap<bool> visitedBackward;

        DynamicArray<string> allPorts = getAllPorts();
        for (int i = 0; i < allPorts.getSize(); i++) {
            distForward.insert(allPorts[i], numeric_limits<double>::infinity());
            distBackward.insert(allPorts[i], numeric_limits<double>::infinity());
            visitedForward.insert(allPorts[i], false);
            visitedBackward.insert(allPorts[i], false);
            prevForward.insert(allPorts[i], "");
            prevBackward.insert(allPorts[i], "");
            arrivalTimeForward.insert(allPorts[i], DateTime(preferredDate, Time(0, 0)));
        }

        distForward.get(start) = 0;
        distBackward.get(end) = 0;
        arrivalTimeForward.get(start) = DateTime(preferredDate, Time(0, 0));

        PriorityQueue<string> pqForward;
        PriorityQueue<string> pqBackward;
        pqForward.push(start, 0);
        pqBackward.push(end, 0);

        string meetingPoint = "";
        double bestCost = numeric_limits<double>::infinity();
        int iterations = 0;
        const int MAX_ITERATIONS = 10000;

        // Alternate between forward and backward search
        while ((!pqForward.empty() || !pqBackward.empty()) && iterations < MAX_ITERATIONS) {
            iterations++;

            // Forward step
            if (!pqForward.empty()) {
                string u = pqForward.pop();

                if (!visitedForward.contains(u)) visitedForward.insert(u, false);
                if (!visitedForward.get(u)) {
                    visitedForward.get(u) = true;

                    if (visitedOrder) {
                        visitedOrder->push_back(u);
                    }

                    // Check if backward search already visited this node
                    if (visitedBackward.contains(u) && visitedBackward.get(u)) {
                        double totalCost = distForward.get(u) + distBackward.get(u);
                        if (totalCost < bestCost) {
                            bestCost = totalCost;
                            meetingPoint = u;
                        }
                    }

                    if (!arrivalTimeForward.contains(u)) {
                        arrivalTimeForward.insert(u, DateTime(preferredDate, Time(0, 0)));
                    }
                    DateTime currentArrival = arrivalTimeForward.get(u);

                    if (hasVertex(u)) {
                        Vertex& vertex = getVertex(u);
                        for (int i = 0; i < vertex.edges.getSize(); i++) {
                            Edge& edge = vertex.edges[i];
                            string v = edge.dest;

                            if (prefs) {
                                if (!prefs->isPortAllowed(v)) continue;
                                if (!prefs->isCompanyAllowed(edge.company)) continue;
                                if (!prefs->isWeatherSafe(edge.weatherRisk)) continue;
                            }

                            if (edge.date.toDays() < currentArrival.date.toDays()) continue;

                            double voyageDuration = computeDuration(edge.depart, edge.arrive);
                            if (prefs && !prefs->isVoyageTimeAllowed(voyageDuration)) continue;

                            DateTime edgeDeparture(edge.date, edge.depart);
                            DateTime newArrival = computeArrival(edgeDeparture, edge.arrive);
                            double layover = calculateLayover(currentArrival, edge);
                            
                            // Feature 18: Check cargo transfer feasibility
                            if (prefs && !prefs->isCargoTransferFeasible(layover)) continue;
                            
                            double portCharges = calculatePortCharges(u, layover);
                            double edgeCost = edge.cost + portCharges;

                            if (!distForward.contains(u)) distForward.insert(u, numeric_limits<double>::infinity());
                            double newDist = distForward.get(u) + edgeCost;

                            if (!distForward.contains(v)) distForward.insert(v, numeric_limits<double>::infinity());

                            if (newDist < distForward.get(v)) {
                                distForward.get(v) = newDist;
                                if (!prevForward.contains(v)) prevForward.insert(v, "");
                                prevForward.get(v) = u;
                                prevEdgeForward.insert(v, edge);
                                arrivalTimeForward.insert(v, newArrival);
                                pqForward.push(v, newDist);
                            }
                        }
                    }
                }
            }

            // Backward step (simplified - explores reverse connections)
            if (!pqBackward.empty()) {
                string u = pqBackward.pop();

                if (!visitedBackward.contains(u)) visitedBackward.insert(u, false);
                if (!visitedBackward.get(u)) {
                    visitedBackward.get(u) = true;

                    if (visitedOrder) {
                        visitedOrder->push_back(u);
                    }

                    // Check if forward search already visited this node
                    if (visitedForward.contains(u) && visitedForward.get(u)) {
                        double totalCost = distForward.get(u) + distBackward.get(u);
                        if (totalCost < bestCost) {
                            bestCost = totalCost;
                            meetingPoint = u;
                        }
                    }

                    // Explore all edges that lead TO this node (reverse search)
                    for (int p = 0; p < allPorts.getSize(); p++) {
                        string srcPort = allPorts[p];
                        if (!hasVertex(srcPort)) continue;
                        Vertex& srcVertex = getVertex(srcPort);

                        for (int e = 0; e < srcVertex.edges.getSize(); e++) {
                            Edge& edge = srcVertex.edges[e];
                            if (edge.dest != u) continue; // Only consider edges TO current node

                            if (prefs) {
                                if (!prefs->isPortAllowed(srcPort)) continue;
                                if (!prefs->isCompanyAllowed(edge.company)) continue;
                                if (!prefs->isWeatherSafe(edge.weatherRisk)) continue;
                            }

                            double edgeCost = edge.cost;
                            if (!distBackward.contains(u)) distBackward.insert(u, numeric_limits<double>::infinity());
                            double newDist = distBackward.get(u) + edgeCost;

                            if (!distBackward.contains(srcPort)) distBackward.insert(srcPort, numeric_limits<double>::infinity());

                            if (newDist < distBackward.get(srcPort)) {
                                distBackward.get(srcPort) = newDist;
                                if (!prevBackward.contains(srcPort)) prevBackward.insert(srcPort, "");
                                prevBackward.get(srcPort) = u;
                                prevEdgeBackward.insert(srcPort, edge);
                                pqBackward.push(srcPort, newDist);
                            }
                        }
                    }
                }
            }

            // Early termination if we found a good path
            if (meetingPoint != "" && bestCost < numeric_limits<double>::infinity()) {
                // Check if continuing could improve the path
                double minForward = pqForward.empty() ? numeric_limits<double>::infinity() : 0;
                double minBackward = pqBackward.empty() ? numeric_limits<double>::infinity() : 0;
                if (minForward + minBackward >= bestCost) {
                    cout << "DEBUG: Bidirectional - Early termination at meeting point: " << meetingPoint << endl;
                    break;
                }
            }
        }

        cout << "DEBUG: Bidirectional - Iterations: " << iterations << ", Meeting point: " << meetingPoint << endl;

        // Reconstruct path if meeting point found
        if (meetingPoint != "") {
            // Build forward path (start -> meeting point)
            DynamicArray<string> forwardPath;
            DynamicArray<Edge> forwardEdges;
            string curr = meetingPoint;
            while (curr != "" && curr != start) {
                forwardPath.push_back(curr);
                if (prevEdgeForward.contains(curr)) {
                    forwardEdges.push_back(prevEdgeForward.get(curr));
                }
                if (prevForward.contains(curr)) {
                    curr = prevForward.get(curr);
                } else break;
            }
            forwardPath.push_back(start);

            // Build backward path (meeting point -> end)
            DynamicArray<string> backwardPath;
            DynamicArray<Edge> backwardEdges;
            curr = meetingPoint;
            while (curr != "" && curr != end) {
                if (prevBackward.contains(curr)) {
                    string next = prevBackward.get(curr);
                    if (next != "") {
                        backwardPath.push_back(next);
                        if (prevEdgeBackward.contains(curr)) {
                            backwardEdges.push_back(prevEdgeBackward.get(curr));
                        }
                    }
                    curr = next;
                } else break;
            }

            // Combine paths: reverse forward path + backward path
            for (int i = forwardPath.getSize() - 1; i >= 0; i--) {
                result.path.append(forwardPath[i]);
                if (arrivalTimeForward.contains(forwardPath[i])) {
                    result.arrivalTimes.append(arrivalTimeForward.get(forwardPath[i]));
                } else {
                    result.arrivalTimes.append(DateTime(preferredDate, Time(0, 0)));
                }
            }

            for (int i = 0; i < backwardPath.getSize(); i++) {
                result.path.append(backwardPath[i]);
                result.arrivalTimes.append(DateTime(preferredDate, Time(0, 0)));
            }

            // Add edges (reverse forward edges + backward edges)
            for (int i = forwardEdges.getSize() - 1; i >= 0; i--) {
                result.edges.append(forwardEdges[i]);
                result.totalCost += forwardEdges[i].cost;
                result.totalTime += computeDuration(forwardEdges[i].depart, forwardEdges[i].arrive);
                result.layoverTimes.append(0.0);
            }

            for (int i = 0; i < backwardEdges.getSize(); i++) {
                result.edges.append(backwardEdges[i]);
                result.totalCost += backwardEdges[i].cost;
                result.totalTime += computeDuration(backwardEdges[i].depart, backwardEdges[i].arrive);
                result.layoverTimes.append(0.0);
            }
        } else {
            // Fallback to regular Dijkstra if bidirectional failed
            cout << "DEBUG: Bidirectional failed, falling back to Dijkstra" << endl;
            return dijkstra(start, end, preferredDate, visitedOrder, prefs);
        }

        return result;
    }

    // Generate subgraph based on filters (company, weather conditions, etc.)
    Graph generateSubgraph(const string& companyFilter = "",
        const DynamicArray<string>& excludePorts = DynamicArray<string>()) const {
        Graph subgraph;

        DynamicArray<string> allPorts = getAllPorts();

        // Copy vertices (ports)
        for (int i = 0; i < allPorts.getSize(); i++) {
            string port = allPorts[i];

            // Check if port should be excluded
            bool excluded = false;
            for (int j = 0; j < excludePorts.getSize(); j++) {
                if (excludePorts[j] == port) {
                    excluded = true;
                    break;
                }
            }
            if (excluded) continue;

            const Vertex& v = getVertex(port);
            subgraph.addVertex(port, v.dockChargePerDay, v.pos);
        }

        // Copy edges (routes) with filtering
        for (int i = 0; i < allPorts.getSize(); i++) {
            string port = allPorts[i];
            if (!subgraph.hasVertex(port)) continue;

            const Vertex& v = getVertex(port);
            for (int j = 0; j < v.edges.getSize(); j++) {
                const Edge& e = v.edges[j];

                // Filter by company
                if (!companyFilter.empty() && e.company != companyFilter) continue;

                // Filter by destination port
                bool destExcluded = false;
                for (int k = 0; k < excludePorts.getSize(); k++) {
                    if (excludePorts[k] == e.dest) {
                        destExcluded = true;
                        break;
                    }
                }
                if (destExcluded) continue;

                if (subgraph.hasVertex(e.dest)) {
                    subgraph.addEdge(port, e.dest, e.company, e.cost, e.date, e.depart, e.arrive, e.weatherRisk);
                }
            }
        }

        return subgraph;
    }
};

void appendPathInfo(Graph::PathInfo& dest, const Graph::PathInfo& src, bool skipFirstPort) {
    if (src.path.isEmpty()) return;

    bool first = true;
    LinkedListNode<string>* pathNode = src.path.getHead();
    while (pathNode) {
        if (!(skipFirstPort && first)) {
            dest.path.append(pathNode->data);
        }
        pathNode = pathNode->next;
        first = false;
    }

    LinkedListNode<Edge>* edgeNode = src.edges.getHead();
    while (edgeNode) {
        dest.edges.append(edgeNode->data);
        edgeNode = edgeNode->next;
    }

    first = true;
    LinkedListNode<DateTime>* arrivalNode = src.arrivalTimes.getHead();
    while (arrivalNode) {
        if (!(skipFirstPort && first)) {
            dest.arrivalTimes.append(arrivalNode->data);
        }
        arrivalNode = arrivalNode->next;
        first = false;
    }

    first = true;
    LinkedListNode<double>* layoverNode = src.layoverTimes.getHead();
    while (layoverNode) {
        if (!(skipFirstPort && first)) {
            dest.layoverTimes.append(layoverNode->data);
        }
        layoverNode = layoverNode->next;
        first = false;
    }

    dest.totalCost += src.totalCost;
    dest.totalTime += src.totalTime;
    dest.totalLayoverCharges += src.totalLayoverCharges;
}

DateTime getLastArrival(const Graph::PathInfo& info, const Date& fallbackDate) {
    LinkedListNode<DateTime>* node = info.arrivalTimes.getHead();
    DateTime last(fallbackDate, Time(0, 0));
    while (node) {
        last = node->data;
        node = node->next;
    }
    return last;
}

void clearPathInfo(Graph::PathInfo& info) {
    info.path.clear();
    info.edges.clear();
    info.arrivalTimes.clear();
    info.layoverTimes.clear();
    info.totalCost = 0.0;
    info.totalTime = 0.0;
    info.totalLayoverCharges = 0.0;
}

// ==================== ROUTE CACHING SYSTEM ====================
struct RouteCacheKey {
    string origin;
    string destination;
    string dateStr;
    bool useDijkstra;
    string companyFilter;
    bool weatherFilter;
    
    bool operator==(const RouteCacheKey& other) const {
        return origin == other.origin && 
               destination == other.destination && 
               dateStr == other.dateStr &&
               useDijkstra == other.useDijkstra &&
               companyFilter == other.companyFilter &&
               weatherFilter == other.weatherFilter;
    }
};

struct RouteCacheEntry {
    Graph::PathInfo path;
    bool isValid;
    time_t timestamp;
    
    RouteCacheEntry() : isValid(false), timestamp(0) {}
};

class RouteCache {
private:
    static const int MAX_CACHE_SIZE = 50;
    static const int CACHE_EXPIRY_SECONDS = 300; // 5 minutes
    
    DynamicArray<RouteCacheKey> keys;
    DynamicArray<RouteCacheEntry> entries;
    
public:
    void store(const RouteCacheKey& key, const Graph::PathInfo& path) {
        // Check if already exists
        for (int i = 0; i < keys.getSize(); i++) {
            if (keys[i] == key) {
                entries[i].path = path;
                entries[i].isValid = true;
                entries[i].timestamp = time(nullptr);
                return;
            }
        }
        
        // Evict oldest if full
        if (keys.getSize() >= MAX_CACHE_SIZE) {
            keys.removeAt(0);
            entries.removeAt(0);
        }
        
        RouteCacheEntry entry;
        entry.path = path;
        entry.isValid = true;
        entry.timestamp = time(nullptr);
        
        keys.push_back(key);
        entries.push_back(entry);
    }
    
    bool lookup(const RouteCacheKey& key, Graph::PathInfo& result) {
        time_t now = time(nullptr);
        for (int i = 0; i < keys.getSize(); i++) {
            if (keys[i] == key && entries[i].isValid) {
                // Check expiry
                if (now - entries[i].timestamp < CACHE_EXPIRY_SECONDS) {
                    result = entries[i].path;
                    return true;
                } else {
                    entries[i].isValid = false;
                }
            }
        }
        return false;
    }
    
    void invalidate() {
        for (int i = 0; i < entries.getSize(); i++) {
            entries[i].isValid = false;
        }
    }
    
    int size() const { return keys.getSize(); }
};

// Global route cache
RouteCache routeCache;

// ==================== ROUTE QUALITY SCORING ====================
struct RouteQualityScore {
    double overallScore;      // 0-100 scale
    double costScore;         // Lower cost = higher score
    double timeScore;         // Lower time = higher score
    double reliabilityScore;  // Weather risk consideration
    double convenienceScore;  // Fewer stops = higher score
    string grade;             // A+, A, B, C, D, F
    
    RouteQualityScore() : overallScore(0), costScore(0), timeScore(0), 
                          reliabilityScore(0), convenienceScore(0), grade("N/A") {}
};

RouteQualityScore calculateRouteQuality(const Graph::PathInfo& path, double avgCost = 5000, double avgTime = 48) {
    RouteQualityScore score;
    
    if (path.path.isEmpty()) {
        score.grade = "N/A";
        return score;
    }
    
    // Cost score (normalized against average - lower is better)
    if (path.totalCost > 0) {
        double costRatio = avgCost / path.totalCost;
        score.costScore = min(100.0, costRatio * 50); // Cap at 100
    } else {
        score.costScore = 100;
    }
    
    // Time score (normalized against average - lower is better)
    if (path.totalTime > 0) {
        double timeRatio = avgTime / path.totalTime;
        score.timeScore = min(100.0, timeRatio * 50); // Cap at 100
    } else {
        score.timeScore = 100;
    }
    
    // Reliability score based on weather risks in route
    int totalWeatherRisk = 0;
    int edgeCount = 0;
    LinkedListNode<Edge>* edgeNode = path.edges.getHead();
    while (edgeNode) {
        totalWeatherRisk += edgeNode->data.weatherRisk;
        edgeCount++;
        edgeNode = edgeNode->next;
    }
    if (edgeCount > 0) {
        double avgRisk = (double)totalWeatherRisk / edgeCount;
        score.reliabilityScore = max(0.0, 100.0 - (avgRisk * 20)); // Each risk level reduces by 20
    } else {
        score.reliabilityScore = 100;
    }
    
    // Convenience score (fewer legs = better)
    int legCount = path.path.size() - 1;
    if (legCount <= 1) score.convenienceScore = 100;
    else if (legCount == 2) score.convenienceScore = 90;
    else if (legCount == 3) score.convenienceScore = 75;
    else if (legCount <= 5) score.convenienceScore = 60;
    else score.convenienceScore = max(20.0, 100.0 - legCount * 10);
    
    // Overall score (weighted average)
    score.overallScore = (score.costScore * 0.35 + 
                          score.timeScore * 0.30 + 
                          score.reliabilityScore * 0.20 + 
                          score.convenienceScore * 0.15);
    
    // Assign grade
    if (score.overallScore >= 95) score.grade = "A+";
    else if (score.overallScore >= 90) score.grade = "A";
    else if (score.overallScore >= 85) score.grade = "A-";
    else if (score.overallScore >= 80) score.grade = "B+";
    else if (score.overallScore >= 75) score.grade = "B";
    else if (score.overallScore >= 70) score.grade = "B-";
    else if (score.overallScore >= 65) score.grade = "C+";
    else if (score.overallScore >= 60) score.grade = "C";
    else if (score.overallScore >= 55) score.grade = "C-";
    else if (score.overallScore >= 50) score.grade = "D";
    else score.grade = "F";
    
    return score;
}

// ==================== PATHFINDING ERROR HANDLING ====================
struct PathfindingResult {
    Graph::PathInfo path;
    bool success;
    string errorCode;
    string errorMessage;
    string suggestion;
    int iterationsUsed;
    bool timedOut;
    bool cacheHit;
    RouteQualityScore quality;
    
    PathfindingResult() : success(false), iterationsUsed(0), timedOut(false), cacheHit(false) {}
};

// Check if graph has disconnected components between two ports
bool arePortsConnected(Graph& graph, const string& port1, const string& port2, 
                       DynamicArray<string>& reachableFromPort1) {
    if (!graph.hasVertex(port1) || !graph.hasVertex(port2)) return false;
    
    // BFS from port1 to find all reachable ports
    DynamicArray<string> visited;
    DynamicArray<string> queue;
    queue.push_back(port1);
    visited.push_back(port1);
    
    int iterations = 0;
    const int MAX_ITERATIONS = 10000;
    
    while (queue.getSize() > 0 && iterations < MAX_ITERATIONS) {
        string current = queue[0];
        queue.removeAt(0);
        reachableFromPort1.push_back(current);
        
        if (current == port2) return true; // Found connection
        
        Vertex& vertex = graph.getVertex(current);
        for (int i = 0; i < vertex.edges.getSize(); i++) {
            string neighbor = vertex.edges[i].dest;
            bool alreadyVisited = false;
            for (int j = 0; j < visited.getSize(); j++) {
                if (visited[j] == neighbor) {
                    alreadyVisited = true;
                    break;
                }
            }
            if (!alreadyVisited && graph.hasVertex(neighbor)) {
                visited.push_back(neighbor);
                queue.push_back(neighbor);
            }
        }
        iterations++;
    }
    
    return false;
}

// Find alternative ports near the destination
DynamicArray<string> findAlternativePorts(Graph& graph, const string& targetPort, 
                                          const DynamicArray<string>& reachablePorts, int maxSuggestions = 3) {
    DynamicArray<string> alternatives;
    
    if (!graph.hasVertex(targetPort)) return alternatives;
    
    sf::Vector2f targetPos = graph.getVertex(targetPort).pos;
    
    // Find closest reachable ports to target
    DynamicArray<pair<double, string>> distances;
    for (int i = 0; i < reachablePorts.getSize(); i++) {
        if (reachablePorts[i] == targetPort) continue;
        if (!graph.hasVertex(reachablePorts[i])) continue;
        
        sf::Vector2f pos = graph.getVertex(reachablePorts[i]).pos;
        double dist = sqrt(pow(pos.x - targetPos.x, 2) + pow(pos.y - targetPos.y, 2));
        distances.push_back(make_pair(dist, reachablePorts[i]));
    }
    
    // Simple bubble sort to get closest
    for (int i = 0; i < distances.getSize() - 1; i++) {
        for (int j = 0; j < distances.getSize() - i - 1; j++) {
            if (distances[j].first > distances[j + 1].first) {
                auto temp = distances[j];
                distances[j] = distances[j + 1];
                distances[j + 1] = temp;
            }
        }
    }
    
    for (int i = 0; i < min(maxSuggestions, distances.getSize()); i++) {
        alternatives.push_back(distances[i].second);
    }
    
    return alternatives;
}

// Find available dates for a route
DynamicArray<Date> findAvailableDates(Graph& graph, const string& origin, const string& dest, 
                                      const Date& aroundDate, int daysRange = 7) {
    DynamicArray<Date> availableDates;
    
    if (!graph.hasVertex(origin)) return availableDates;
    
    Vertex& vertex = graph.getVertex(origin);
    for (int i = 0; i < vertex.edges.getSize(); i++) {
        Edge& edge = vertex.edges[i];
        if (edge.dest == dest) {
            // Check if date is within range
            int daysDiff = abs((edge.date.day - aroundDate.day) + 
                              (edge.date.month - aroundDate.month) * 30 +
                              (edge.date.year - aroundDate.year) * 365);
            if (daysDiff <= daysRange) {
                bool alreadyAdded = false;
                for (int j = 0; j < availableDates.getSize(); j++) {
                    if (availableDates[j] == edge.date) {
                        alreadyAdded = true;
                        break;
                    }
                }
                if (!alreadyAdded) {
                    availableDates.push_back(edge.date);
                }
            }
        }
    }
    
    return availableDates;
}

// Generate comprehensive error message with suggestions
string generateRouteErrorSuggestion(Graph& graph, const string& origin, const string& dest, 
                                    const Date& date, const string& errorCode) {
    string suggestion = "";
    
    if (errorCode == "DISCONNECTED") {
        DynamicArray<string> reachable;
        arePortsConnected(graph, origin, dest, reachable);
        
        DynamicArray<string> alternatives = findAlternativePorts(graph, dest, reachable);
        if (alternatives.getSize() > 0) {
            suggestion = "Alternative destinations: ";
            for (int i = 0; i < alternatives.getSize(); i++) {
                suggestion += alternatives[i];
                if (i < alternatives.getSize() - 1) suggestion += ", ";
            }
        }
    }
    else if (errorCode == "NO_ROUTE_DATE") {
        DynamicArray<Date> dates = findAvailableDates(graph, origin, dest, date);
        if (dates.getSize() > 0) {
            suggestion = "Available dates: ";
            for (int i = 0; i < min(3, dates.getSize()); i++) {
                suggestion += dates[i].toString();
                if (i < min(3, dates.getSize()) - 1) suggestion += ", ";
            }
        } else {
            suggestion = "Try different date or check direct connections";
        }
    }
    else if (errorCode == "TIMEOUT") {
        suggestion = "Route too complex. Try:\n- Fewer stopovers\n- Disable weather filtering";
    }
    else if (errorCode == "FILTERED_OUT") {
        suggestion = "All routes filtered. Try:\n- Different company\n- Lower weather threshold\n- Remove cargo constraints";
    }
    
    return suggestion;
}

// Helper function to get weather risk description
string getWeatherDescription(int weatherRisk) {
    switch(weatherRisk) {
        case 0: return "Calm seas";
        case 1: return "Light winds";
        case 2: return "Moderate conditions";
        case 3: return "Rough seas";
        case 4: return "STORM WARNING";
        case 5: return "SEVERE STORM";
        default: return "Unknown";
    }
}

// Helper function to get weather color
sf::Color getWeatherColor(int weatherRisk, int alpha = 255) {
    switch(weatherRisk) {
        case 0: return sf::Color(0, 173, 181, alpha);      // Calm - Teal
        case 1: return sf::Color(100, 200, 180, alpha);    // Light - Light teal
        case 2: return sf::Color(255, 183, 3, alpha);      // Moderate - Gold
        case 3: return sf::Color(255, 140, 0, alpha);      // Rough - Orange
        case 4: return sf::Color(255, 80, 80, alpha);      // Storm warning - Red
        case 5: return sf::Color(180, 0, 0, alpha);        // Severe storm - Dark red
        default: return sf::Color(0, 173, 181, alpha);
    }
}

// Visual port filtering for avoided/congested ports
void drawFilteredPort(sf::RenderWindow& window, const sf::Vector2f& pos, 
                      float radius, const string& reason, const sf::Font& font) {
    // Faded port circle
    sf::CircleShape port(radius);
    port.setPosition(pos.x - radius, pos.y - radius);
    port.setFillColor(sf::Color(80, 80, 80, 90));
    port.setOutlineThickness(2);
    port.setOutlineColor(sf::Color(150, 50, 50, 150));
    window.draw(port);
    
    // Red X overlay
    sf::RectangleShape line1(sf::Vector2f(radius * 1.8f, 2));
    line1.setPosition(pos.x - radius * 0.9f, pos.y);
    line1.setRotation(45);
    line1.setFillColor(sf::Color(200, 50, 50, 180));
    window.draw(line1);
    
    sf::RectangleShape line2(sf::Vector2f(radius * 1.8f, 2));
    line2.setPosition(pos.x - radius * 0.9f, pos.y);
    line2.setRotation(-45);
    line2.setFillColor(sf::Color(200, 50, 50, 180));
    window.draw(line2);
    
    // "AVOIDED" label
    sf::Text label;
    label.setFont(font);
    label.setCharacterSize(8);
    label.setFillColor(sf::Color(200, 50, 50, 200));
    label.setString("AVOIDED");
    sf::FloatRect labelBounds = label.getLocalBounds();
    label.setPosition(pos.x - labelBounds.width / 2, pos.y + radius + 5);
    window.draw(label);
}

DynamicArray<string> collectCompanies(const Graph& graph) {
    DynamicArray<string> companies;
    DynamicArray<string> ports = graph.getAllPorts();
    for (int i = 0; i < ports.getSize(); i++) {
        if (!graph.hasVertex(ports[i])) continue;
        const Vertex& vertex = graph.getVertex(ports[i]);
        for (int e = 0; e < vertex.edges.getSize(); e++) {
            const string& company = vertex.edges[e].company;
            if (!dynamicArrayContains(companies, company)) {
                companies.push_back(company);
            }
        }
    }
    return companies;
}

// ==================== Parsing Functions ====================

Time parseTime(const string& timeStr) {
    int h = 0, m = 0;
    size_t colonPos = timeStr.find(':');
    if (colonPos != string::npos) {
        try {
        h = stoi(timeStr.substr(0, colonPos));
        m = stoi(timeStr.substr(colonPos + 1));
            // Validate time range
            if (h < 0 || h > 23 || m < 0 || m > 59) {
                cerr << "Warning: Invalid time format: " << timeStr << ", using 00:00" << endl;
                return Time(0, 0);
            }
        } catch (const exception& e) {
            cerr << "Warning: Error parsing time: " << timeStr << ", using 00:00" << endl;
            return Time(0, 0);
        }
    }
    return Time(h, m);
}

Date parseDate(const string& dateStr) {
    // Format: DD/MM/YYYY or YYYY-MM-DD
    int d = 1, m = 1, y = 2024;

    size_t slash1 = dateStr.find('/');
    size_t slash2 = dateStr.rfind('/');
    size_t dash1 = dateStr.find('-');
    size_t dash2 = dateStr.rfind('-');

    try {
    if (slash1 != string::npos && slash2 != string::npos) {
        // DD/MM/YYYY
        d = stoi(dateStr.substr(0, slash1));
        m = stoi(dateStr.substr(slash1 + 1, slash2 - slash1 - 1));
        y = stoi(dateStr.substr(slash2 + 1));
            // Basic validation
            if (d < 1 || d > 31 || m < 1 || m > 12 || y < 2000 || y > 2100) {
                cerr << "Warning: Invalid date format: " << dateStr << ", using 1/1/2024" << endl;
                return Date(1, 1, 2024);
            }
    }
    else if (dash1 != string::npos && dash2 != string::npos) {
        // YYYY-MM-DD
        y = stoi(dateStr.substr(0, dash1));
        m = stoi(dateStr.substr(dash1 + 1, dash2 - dash1 - 1));
        d = stoi(dateStr.substr(dash2 + 1));
            // Basic validation
            if (d < 1 || d > 31 || m < 1 || m > 12 || y < 2000 || y > 2100) {
                cerr << "Warning: Invalid date format: " << dateStr << ", using 1/1/2024" << endl;
                return Date(1, 1, 2024);
            }
        }
    } catch (const exception& e) {
        cerr << "Warning: Error parsing date: " << dateStr << ", using 1/1/2024" << endl;
        return Date(1, 1, 2024);
    }

    return Date(d, m, y);
}

void loadRoutes(Graph& graph, const string& filename) {
    ifstream file(filename);
    if (!file.is_open()) {
        cerr << "Error: Could not open " << filename << endl;
        return;
    }

    // Seed random number generator for weather risk assignment
    srand(static_cast<unsigned int>(time(nullptr)));
    
    string line;
    int routeCount = 0;
    int stormyRoutes = 0;
    
    while (getline(file, line)) {
        if (line.empty()) continue;

        istringstream iss(line);
        string origin, dest, dateStr, departStr, arriveStr, company;
        double cost;

        // Read all fields and validate
        if (!(iss >> origin >> dest >> dateStr >> departStr >> arriveStr >> cost >> company)) {
            cerr << "Warning: Skipping malformed line: " << line << endl;
            continue;
        }

        // Validate cost is non-negative
        if (cost < 0) {
            cerr << "Warning: Negative cost found, setting to 0: " << line << endl;
            cost = 0;
        }

        Date date = parseDate(dateStr);
        Time depart = parseTime(departStr);
        Time arrive = parseTime(arriveStr);
        
        // Feature 11: Assign random weather risk (0-5 scale)
        // Most routes are calm (0-2), some moderate (3), few stormy (4-5)
        int weatherRisk = 0;
        int weatherRoll = rand() % 100;
        if (weatherRoll < 60) weatherRisk = 0;       // 60% calm
        else if (weatherRoll < 80) weatherRisk = 1;  // 20% light winds
        else if (weatherRoll < 90) weatherRisk = 2;  // 10% moderate
        else if (weatherRoll < 96) weatherRisk = 3;  // 6% rough seas
        else if (weatherRoll < 99) weatherRisk = 4;  // 3% storm warning
        else weatherRisk = 5;                         // 1% severe storm
        
        if (weatherRisk >= 4) stormyRoutes++;

        // Add vertices if not present
        if (!graph.hasVertex(origin)) {
            graph.addVertex(origin, 0);
        }
        if (!graph.hasVertex(dest)) {
            graph.addVertex(dest, 0);
        }

        graph.addEdge(origin, dest, company, cost, date, depart, arrive, weatherRisk);
        routeCount++;
        
        // Add reverse route (bidirectional) with slightly adjusted times for realistic routing
        // This greatly improves route finding success rate
        Time reverseDepart(arrive.hour, arrive.minute);
        Time reverseArrive(depart.hour, depart.minute);
        // Offset the reverse route by 1-3 days for variety
        Date reverseDate = date;
        reverseDate.day = ((date.day - 1 + (rand() % 3) + 1) % 28) + 1; // Offset 1-3 days
        int reverseWeatherRisk = max(0, weatherRisk + (rand() % 3 - 1)); // Slightly vary weather
        if (reverseWeatherRisk > 5) reverseWeatherRisk = 5;
        
        graph.addEdge(dest, origin, company, cost * (0.95 + (rand() % 10) / 100.0), reverseDate, reverseDepart, reverseArrive, reverseWeatherRisk);
        routeCount++;
    }

    file.close();
    DynamicArray<string> allPorts = graph.getAllPorts();
    DynamicArray<string> companyOptions = collectCompanies(graph);
    cout << "Routes loaded successfully. Total ports: " << allPorts.getSize() << endl;
    cout << "Total routes: " << routeCount << ", Stormy routes (risk>=4): " << stormyRoutes << endl;
}

void loadPortCharges(Graph& graph, const string& filename) {
    ifstream file(filename);
    if (!file.is_open()) {
        cerr << "Error: Could not open " << filename << endl;
        return;
    }

    string line;
    while (getline(file, line)) {
        if (line.empty()) continue;

        istringstream iss(line);
        string portName;
        double charge;

        iss >> portName >> charge;

        if (graph.hasVertex(portName)) {
            graph.getVertex(portName).dockChargePerDay = charge;
        }
        else {
            graph.addVertex(portName, charge);
        }
    }

    file.close();
    cout << "Port charges loaded successfully." << endl;
}

void loadPortCoords(Graph& graph, const string& filename) {
    ifstream file(filename);
    if (!file.is_open()) {
        // File doesn't exist, will use force-directed layout
        return;
    }

    string line;
    while (getline(file, line)) {
        if (line.empty()) continue;

        istringstream iss(line);
        string portName;
        float x, y;

        iss >> portName >> x >> y;

        if (graph.hasVertex(portName)) {
            graph.getVertex(portName).pos = sf::Vector2f(x, y);
        }
    }

    file.close();
    cout << "Port coordinates loaded successfully." << endl;
}

// Improved force-directed layout with better spacing
void autoLayoutPorts(Graph& graph, int width, int height) {
    DynamicArray<string> ports = graph.getAllPorts();
    int n = ports.getSize();
    
    if (n == 0) return;

    // Initialize with grid-based positions for better starting point
    int cols = (int)ceil(sqrt((float)n * width / height));
    int rows = (n + cols - 1) / cols;
    float cellWidth = (float)(width - 150) / max(1, cols);
    float cellHeight = (float)(height - 150) / max(1, rows);
    
    for (int i = 0; i < n; i++) {
        int col = i % cols;
        int row = i / cols;
        // Add some randomness to avoid perfect grid
        float x = 75 + col * cellWidth + cellWidth / 2 + (rand() % 40 - 20);
        float y = 75 + row * cellHeight + cellHeight / 2 + (rand() % 40 - 20);
        graph.getVertex(ports[i]).pos = sf::Vector2f(x, y);
    }

    // Force-directed refinement with stronger repulsion
    const int iterations = 150;
    const float k = 120.0f; // INCREASED ideal spring length for more spacing
    const float repulsionStrength = 2.5f; // INCREASED repulsion multiplier
    const float attractionStrength = 0.3f; // REDUCED attraction
    const float c = 0.08f;  // Cooling factor

    for (int iter = 0; iter < iterations; iter++) {
        float temp = 15.0f * (1.0f - (float)iter / iterations);

        for (int i = 0; i < n; i++) {
            sf::Vector2f force(0, 0);
            sf::Vector2f& pos1 = graph.getVertex(ports[i]).pos;

            // Strong repulsion from all other nodes
            for (int j = 0; j < n; j++) {
                if (i == j) continue;
                sf::Vector2f& pos2 = graph.getVertex(ports[j]).pos;
                sf::Vector2f delta = pos1 - pos2;
                float dist = sqrt(delta.x * delta.x + delta.y * delta.y);
                if (dist < 1) dist = 1;
                
                // Stronger repulsion at close distances
                float repulsion = repulsionStrength * k * k / (dist * dist);
                force += delta / dist * repulsion;
            }

            // Weaker attraction from connected edges
            Vertex& vertex = graph.getVertex(ports[i]);
            for (int e = 0; e < vertex.edges.getSize(); e++) {
                string neighbor = vertex.edges[e].dest;
                if (graph.hasVertex(neighbor)) {
                    sf::Vector2f& pos2 = graph.getVertex(neighbor).pos;
                    sf::Vector2f delta = pos2 - pos1;
                    float dist = sqrt(delta.x * delta.x + delta.y * delta.y);
                    if (dist > k) { // Only attract if beyond ideal distance
                        float attraction = attractionStrength * (dist - k) / k;
                        force += delta / dist * attraction;
                    }
                }
            }

            // Apply force with temperature
            float forceMag = sqrt(force.x * force.x + force.y * force.y);
            if (forceMag > temp) {
                force = force / forceMag * temp;
            }

            pos1 += force * c;

            // Keep within bounds with padding
            float padding = 60;
            if (pos1.x < padding) pos1.x = padding;
            if (pos1.x > width - padding) pos1.x = width - padding;
            if (pos1.y < padding) pos1.y = padding;
            if (pos1.y > height - padding) pos1.y = height - padding;
        }
    }
    
    // Final pass: ensure minimum spacing between overlapping ports
    const float minDist = 45.0f; // Minimum distance between ports
    for (int pass = 0; pass < 5; pass++) {
        for (int i = 0; i < n; i++) {
            sf::Vector2f& pos1 = graph.getVertex(ports[i]).pos;
            for (int j = i + 1; j < n; j++) {
                sf::Vector2f& pos2 = graph.getVertex(ports[j]).pos;
                sf::Vector2f delta = pos2 - pos1;
                float dist = sqrt(delta.x * delta.x + delta.y * delta.y);
                if (dist < minDist && dist > 0.1f) {
                    // Push apart
                    float push = (minDist - dist) / 2.0f;
                    sf::Vector2f pushDir = delta / dist;
                    pos1 -= pushDir * push;
                    pos2 += pushDir * push;
                    
                    // Keep in bounds
                    float padding = 60;
                    if (pos1.x < padding) pos1.x = padding;
                    if (pos1.x > width - padding) pos1.x = width - padding;
                    if (pos1.y < padding) pos1.y = padding;
                    if (pos1.y > height - padding) pos1.y = height - padding;
                    if (pos2.x < padding) pos2.x = padding;
                    if (pos2.x > width - padding) pos2.x = width - padding;
                    if (pos2.y < padding) pos2.y = padding;
                    if (pos2.y > height - padding) pos2.y = height - padding;
                }
            }
        }
    }

    cout << "Auto-layout completed with " << n << " ports." << endl;
}

// ==================== Date/Time Validation ====================

struct DateValidation {
    bool isValid;
    string errorMessage;
};

DateValidation validateDate(const Date& date) {
    DateValidation result;
    result.isValid = true;
    result.errorMessage = "";
    
    // Check year range
    if (date.year < 2020 || date.year > 2030) {
        result.isValid = false;
        result.errorMessage = "Year must be between 2020-2030";
        return result;
    }
    
    // Check month range
    if (date.month < 1 || date.month > 12) {
        result.isValid = false;
        result.errorMessage = "Month must be between 1-12";
        return result;
    }
    
    // Check day range based on month
    int daysInMonth[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    
    // Leap year check
    bool isLeap = (date.year % 4 == 0 && date.year % 100 != 0) || (date.year % 400 == 0);
    if (isLeap && date.month == 2) {
        daysInMonth[1] = 29;
    }
    
    if (date.day < 1 || date.day > daysInMonth[date.month - 1]) {
        result.isValid = false;
        result.errorMessage = "Invalid day for this month.";
        if (date.month == 2 && !isLeap) {
            result.errorMessage += " (February has 28 days)";
        }
        return result;
    }
    
    return result;
}

Time parseTimeWithValidation(const string& timeStr, bool& success) {
    success = false;
    int h = 0, m = 0;
    size_t colonPos = timeStr.find(':');
    
    if (colonPos == string::npos) {
        return Time(0, 0);
    }
    
    try {
        h = stoi(timeStr.substr(0, colonPos));
        m = stoi(timeStr.substr(colonPos + 1));
        
        if (h < 0 || h > 23 || m < 0 || m > 59) {
            return Time(0, 0);
        }
        
        success = true;
        return Time(h, m);
    }
    catch (const exception& e) {
        return Time(0, 0);
    }
}

// ==================== LAYOUT RECALCULATION ====================
struct LayoutDimensions {
    int WIDTH, HEIGHT;
    int SIDEBAR_WIDTH, RIGHT_PANEL_WIDTH;
    int TOP_BAR_HEIGHT, BOTTOM_BAR_HEIGHT;
    int CANVAS_WIDTH, CANVAS_HEIGHT;
    int BASE_FONT_SIZE;
    float SCALE;           // Global UI scale factor (1.0 = 1080p baseline)
    float FONT_SCALE;      // Font-specific scale
};

LayoutDimensions calculateLayout(int width, int height) {
    LayoutDimensions dims;
    dims.WIDTH = width;
    dims.HEIGHT = height;
    
    // Calculate scale factor based on 1080p as baseline (1920x1080)
    float baseWidth = 1920.0f;
    float baseHeight = 1080.0f;
    dims.SCALE = min((float)width / baseWidth, (float)height / baseHeight);
    dims.FONT_SCALE = dims.SCALE;
    
    // Ensure minimum scale for readability
    if (dims.SCALE < 0.7f) dims.SCALE = 0.7f;
    if (dims.FONT_SCALE < 0.8f) dims.FONT_SCALE = 0.8f;
    
    // For very high resolutions, cap the scale to avoid oversized elements
    if (dims.SCALE > 1.5f) dims.SCALE = 1.5f;
    if (dims.FONT_SCALE > 1.4f) dims.FONT_SCALE = 1.4f;
    
    dims.SIDEBAR_WIDTH = (int)(width * 0.18);   // Slightly narrower for fullscreen
    dims.RIGHT_PANEL_WIDTH = (int)(width * 0.22);
    dims.TOP_BAR_HEIGHT = (int)(height * 0.06);
    dims.BOTTOM_BAR_HEIGHT = (int)(height * 0.03);
    dims.CANVAS_WIDTH = width - dims.SIDEBAR_WIDTH - dims.RIGHT_PANEL_WIDTH;
    dims.CANVAS_HEIGHT = height - dims.TOP_BAR_HEIGHT - dims.BOTTOM_BAR_HEIGHT;
    dims.BASE_FONT_SIZE = (int)(14 * dims.FONT_SCALE);
    
    return dims;
}

// Helper function to scale font sizes
int scaledFont(int baseSize, float fontScale) {
    return max(8, (int)(baseSize * fontScale));
}

// Helper function to scale dimensions
float scaledDim(float baseDim, float scale) {
    return baseDim * scale;
}

// ==================== Main Application ====================

int main() {
    // Get desktop resolution for fullscreen
    sf::VideoMode desktop = sf::VideoMode::getDesktopMode();
    
    // Start in FULLSCREEN mode using desktop resolution
    bool isFullscreen = true;
    LayoutDimensions layout = calculateLayout(desktop.width, desktop.height);
    
    // Extract dimensions for easier access
    int WIDTH = layout.WIDTH;
    int HEIGHT = layout.HEIGHT;
    int SIDEBAR_WIDTH = layout.SIDEBAR_WIDTH;
    int RIGHT_PANEL_WIDTH = layout.RIGHT_PANEL_WIDTH;
    int TOP_BAR_HEIGHT = layout.TOP_BAR_HEIGHT;
    int BOTTOM_BAR_HEIGHT = layout.BOTTOM_BAR_HEIGHT;
    int CANVAS_WIDTH = layout.CANVAS_WIDTH;
    int CANVAS_HEIGHT = layout.CANVAS_HEIGHT;
    int BASE_FONT_SIZE = layout.BASE_FONT_SIZE;
    float SCALE = layout.SCALE;
    float FONT_SCALE = layout.FONT_SCALE;
    
    // Create fullscreen window
    sf::RenderWindow window(sf::VideoMode(WIDTH, HEIGHT), "OceanRoute Nav - Maritime Route Visualizer", 
                            sf::Style::Fullscreen);
    window.setFramerateLimit(60);
    
    cout << "=== DISPLAY INFO ===" << endl;
    cout << "Resolution: " << WIDTH << "x" << HEIGHT << endl;
    cout << "UI Scale: " << SCALE << ", Font Scale: " << FONT_SCALE << endl;
    
    // View for canvas (map area)
    sf::View canvasView(sf::FloatRect(0, 0, CANVAS_WIDTH, CANVAS_HEIGHT));
    canvasView.setViewport(sf::FloatRect(
        (float)SIDEBAR_WIDTH / WIDTH, 
        (float)TOP_BAR_HEIGHT / HEIGHT,
        (float)CANVAS_WIDTH / WIDTH, 
        (float)CANVAS_HEIGHT / HEIGHT
    ));
    
    // Map pan
    sf::Vector2f mapOffset(0, 0);

    // Load graph
    Graph graph;
    loadRoutes(graph, "Routes.txt");
    loadPortCharges(graph, "PortCharges.txt");
    
    // Collect shipping companies
    DynamicArray<string> companyOptions = collectCompanies(graph);
    
    // Print route statistics
    cout << "\n=== OCEANROUTE NAV INITIALIZED ===" << endl;
    cout << "Total routes loaded: " << graph.countRoutes() << endl;
    cout << "Stormy routes (risk>=4): " << graph.countStormyRoutes(4) << endl;
    cout << "Available companies: ";
    for (int i = 0; i < companyOptions.getSize(); i++) {
        cout << companyOptions[i];
        if (i < companyOptions.getSize() - 1) cout << ", ";
    }
    cout << endl;
    cout << "=================================\n" << endl;

    // Try to load map and coordinates
    sf::Texture mapTexture;
    bool hasMapBackground = mapTexture.loadFromFile("map.png");
    sf::Sprite mapSprite;
    if (hasMapBackground) {
        mapSprite.setTexture(mapTexture);
        float scaleX = (float)WIDTH / mapTexture.getSize().x;
        float scaleY = (float)HEIGHT / mapTexture.getSize().y;
        mapSprite.setScale(scaleX, scaleY);
    }

    loadPortCoords(graph, "PortsCoords.txt");

    // Auto-layout if no coordinates
    DynamicArray<string> allPorts = graph.getAllPorts();
    bool needsLayout = true;
    for (int i = 0; i < allPorts.getSize(); i++) {
        if (graph.getVertex(allPorts[i]).pos.x != 0 || graph.getVertex(allPorts[i]).pos.y != 0) {
            needsLayout = false;
            break;
        }
    }

    if (needsLayout) {
        autoLayoutPorts(graph, CANVAS_WIDTH, CANVAS_HEIGHT);
    }

    // UI State
    string selectedOrigin = "";
    string selectedDestination = "";
    Date selectedDate(10, 12, 2024);
    bool useDijkstra = true;
    bool showHelp = false; // Start with help closed
    bool showDijkstraInfo = false; // Dijkstra algorithm visualization overlay
    bool showRouteResult = false; // Route result modal popup
    bool routeSuccess = false; // Whether route was found successfully
    
    // Route result data for display
    struct RouteResult {
        string origin;
        string destination;
        string dateStr;
        string algorithm;
        int legCount;
        int portCount;
        double totalCost;
        double totalTime;
        double layoverCharges;
        DynamicArray<string> pathPorts;
        DynamicArray<string> legDetails;
        string errorMessage;
        bool isError;
        
        void clear() {
            origin = destination = dateStr = algorithm = errorMessage = "";
            legCount = portCount = 0;
            totalCost = totalTime = layoverCharges = 0;
            pathPorts.clear();
            legDetails.clear();
            isError = false;
        }
    } routeResult;
    
    // Error Popup for in-window error messages
    struct ErrorPopup {
        bool isVisible;
        string errorTitle;
        string errorMessage;
        sf::Clock displayTimer;
        float displayDuration; // seconds
        
        ErrorPopup() : isVisible(false), displayDuration(5.0f) {}
        
        void show(const string& title, const string& message, float duration = 5.0f) {
            errorTitle = title;
            errorMessage = message;
            displayDuration = duration;
            isVisible = true;
            displayTimer.restart();
        }
        
        void update() {
            if (isVisible && displayTimer.getElapsedTime().asSeconds() > displayDuration) {
                isVisible = false;
            }
        }
        
        void hide() {
            isVisible = false;
        }
    } errorPopup;
    
    float datePickerY = 0; // Store date picker Y position for click detection
    bool advancedVisualizationMode = false; // Advanced algorithm toggle
    
    // Route Preferences
    RoutePreferences routePrefs;
    string companyFilter = "";
    bool useSubgraph = false;
    Graph filteredGraph = graph;
    
    Graph::PathInfo computedPath;
    DynamicArray<string> visitedNodes;
    int animationStep = 0;
    sf::Clock animationClock;
    
    // Interactive UI State - Dropdown Management
    enum ActiveDropdown {
        NONE,
        ORIGIN,
        DESTINATION,
        DATE_PICKER,
        STOPOVER,
        COMPANY
    };
    ActiveDropdown activeDropdown = NONE;
    
    // Legacy compatibility flags (tied to activeDropdown)
    bool originDropdownOpen = false;
    bool destDropdownOpen = false;
    bool datePickerOpen = false;
    
    // Date picker input state
    enum DateField { DATE_NONE, DATE_DAY, DATE_MONTH, DATE_YEAR };
    DateField activeDateField = DATE_NONE;
    string dayInput = "";
    string monthInput = "";
    string yearInput = "";
    bool dateInputMode = false;  // True when typing in a date field
    
    sf::Vector2f mousePos(0, 0);
    bool mousePressed = false;
    string hoveredPort = "";
    
    // Store button position for click detection
    float findButtonY = 0;
    float multiLegSectionY = 0;
    float addStopButtonY = 0;
    float stopDropdownY = 0;
    bool stopDropdownOpen = false;
    LinkedList<string> itineraryStops;
    DynamicArray<sf::FloatRect> stopRemoveHitboxes;
    DynamicArray<int> stopRemoveIndices;
    DynamicArray<DockingEvent> dockingTimeline;
    bool showDockingPanel = true;
    bool showAlgorithmTimeline = false;
    int algorithmTimelineIndex = 0;
    bool companyDropdownOpen = false;
    float companyDropdownY = 0;
    float companyBoxY = 0;
    int selectedCompanyIndex = -1;
    bool avoidCongestedPorts = false;
    float avoidToggleY = 0;
    
    // Feature 15: Bidirectional Search
    bool useBidirectional = false;
    float bidirectionalToggleY = 0;
    
    // Feature 11: Weather-Aware Filtering
    bool filterByWeather = false;
    int maxWeatherRisk = 3;  // Default: allow up to moderate risk
    float weatherToggleY = 0;
    
    // Feature 18: Cargo Transfer Constraints
    bool filterByCargo = false;
    double cargoWeight = 0.0;  // Cargo weight in tons
    float cargoToggleY = 0;
    
    // Feature 17: Ship Simulation
    ShipSimulation shipSim;
    bool showSimulationControls = false;
    float simControlsY = 0;
    
    // Edge hover info state
    bool showEdgeHover = false;
    string hoveredEdgeFrom = "";
    string hoveredEdgeTo = "";
    Edge hoveredEdgeData;
    sf::Vector2f edgeHoverPos;
    
    // Legend display
    bool showLegend = true;

    // Font - Load arial.ttf from project directory
    sf::Font font;
    bool fontLoaded = false;
    
    // First priority: Load arial.ttf from project directory
    if (font.loadFromFile("arial.ttf")) {
        fontLoaded = true;
        cout << "Font loaded: arial.ttf from project directory" << endl;
    }
    // Fallback: Try Windows system Arial
    else if (font.loadFromFile("C:/Windows/Fonts/arial.ttf")) {
        fontLoaded = true;
        cout << "Font loaded: Arial from Windows system" << endl;
    }
    // Last resort: Try other common locations
    else {
        const char* fallbackFonts[] = {
            "Arial.ttf",
            "C:/Windows/Fonts/calibri.ttf",
            "C:/Windows/Fonts/tahoma.ttf",
            nullptr
        };
        
        for (int i = 0; fallbackFonts[i] != nullptr; i++) {
            if (font.loadFromFile(fallbackFonts[i])) {
                fontLoaded = true;
                cout << "Font loaded: " << fallbackFonts[i] << endl;
                break;
            }
        }
    }
    
    if (!fontLoaded) {
        cout << "Warning: Could not load arial.ttf. Text may not display correctly." << endl;
    }
    
    // Dropdown management helper functions
    auto closeAllDropdowns = [&]() {
        activeDropdown = NONE;
        originDropdownOpen = false;
        destDropdownOpen = false;
        datePickerOpen = false;
        stopDropdownOpen = false;
        companyDropdownOpen = false;
        activeDateField = DATE_NONE;
        dateInputMode = false;
    };
    
    auto openDropdown = [&](ActiveDropdown which) {
        closeAllDropdowns();
        activeDropdown = which;
        switch(which) {
            case ORIGIN: originDropdownOpen = true; break;
            case DESTINATION: destDropdownOpen = true; break;
            case DATE_PICKER: datePickerOpen = true; break;
            case STOPOVER: stopDropdownOpen = true; break;
            case COMPANY: companyDropdownOpen = true; break;
            default: break;
        }
    };

    // Main loop
    while (window.isOpen()) {
        sf::Event event;
        while (window.pollEvent(event)) {
            if (event.type == sf::Event::Closed) {
                window.close();
            }
            
            // Handle window resize
            if (event.type == sf::Event::Resized) {
                // Recalculate layout dimensions
                layout = calculateLayout(event.size.width, event.size.height);
                WIDTH = layout.WIDTH;
                HEIGHT = layout.HEIGHT;
                SIDEBAR_WIDTH = layout.SIDEBAR_WIDTH;
                RIGHT_PANEL_WIDTH = layout.RIGHT_PANEL_WIDTH;
                TOP_BAR_HEIGHT = layout.TOP_BAR_HEIGHT;
                BOTTOM_BAR_HEIGHT = layout.BOTTOM_BAR_HEIGHT;
                CANVAS_WIDTH = layout.CANVAS_WIDTH;
                CANVAS_HEIGHT = layout.CANVAS_HEIGHT;
                BASE_FONT_SIZE = layout.BASE_FONT_SIZE;
                
                // Update canvas view viewport
                canvasView.setSize(CANVAS_WIDTH, CANVAS_HEIGHT);
                canvasView.setViewport(sf::FloatRect(
                    (float)SIDEBAR_WIDTH / WIDTH,
                    (float)TOP_BAR_HEIGHT / HEIGHT,
                    (float)CANVAS_WIDTH / WIDTH,
                    (float)CANVAS_HEIGHT / HEIGHT
                ));
                
                cout << "Window resized to " << WIDTH << "x" << HEIGHT << endl;
            }

            // Update mouse position
            if (event.type == sf::Event::MouseMoved) {
                mousePos = sf::Vector2f(event.mouseMove.x, event.mouseMove.y);
            }
            
            // ==================== DATE INPUT HANDLING ====================
            if (event.type == sf::Event::TextEntered && datePickerOpen && activeDateField != DATE_NONE) {
                char inputChar = static_cast<char>(event.text.unicode);
                
                // Only accept digits
                if (inputChar >= '0' && inputChar <= '9') {
                    switch (activeDateField) {
                        case DATE_DAY:
                            if (dayInput.length() < 2) {
                                dayInput += inputChar;
                                // Auto-advance to month when day is complete
                                if (dayInput.length() == 2) {
                                    int day = stoi(dayInput);
                                    if (day > 31) dayInput = "31";
                                    if (day < 1 && dayInput.length() == 2) dayInput = "01";
                                }
                            }
                            break;
                        case DATE_MONTH:
                            if (monthInput.length() < 2) {
                                monthInput += inputChar;
                                if (monthInput.length() == 2) {
                                    int month = stoi(monthInput);
                                    if (month > 12) monthInput = "12";
                                    if (month < 1 && monthInput.length() == 2) monthInput = "01";
                                }
                            }
                            break;
                        case DATE_YEAR:
                            if (yearInput.length() < 4) {
                                yearInput += inputChar;
                            }
                            break;
                        default:
                            break;
                    }
                }
            }
            
            // Handle special keys for date input
            if (event.type == sf::Event::KeyPressed && datePickerOpen && activeDateField != DATE_NONE) {
                // Backspace to delete
                if (event.key.code == sf::Keyboard::BackSpace) {
                    switch (activeDateField) {
                        case DATE_DAY:
                            if (!dayInput.empty()) dayInput.pop_back();
                            break;
                        case DATE_MONTH:
                            if (!monthInput.empty()) monthInput.pop_back();
                            break;
                        case DATE_YEAR:
                            if (!yearInput.empty()) yearInput.pop_back();
                            break;
                        default:
                            break;
                    }
                }
                // Tab to move between fields
                else if (event.key.code == sf::Keyboard::Tab) {
                    if (event.key.shift) {
                        // Shift+Tab: go backwards
                        switch (activeDateField) {
                            case DATE_DAY: activeDateField = DATE_YEAR; yearInput = ""; break;
                            case DATE_MONTH: activeDateField = DATE_DAY; dayInput = ""; break;
                            case DATE_YEAR: activeDateField = DATE_MONTH; monthInput = ""; break;
                            default: break;
                        }
                    } else {
                        // Tab: go forwards
                        switch (activeDateField) {
                            case DATE_DAY: activeDateField = DATE_MONTH; monthInput = ""; break;
                            case DATE_MONTH: activeDateField = DATE_YEAR; yearInput = ""; break;
                            case DATE_YEAR: activeDateField = DATE_DAY; dayInput = ""; break;
                            default: break;
                        }
                    }
                }
                // Enter to confirm
                else if (event.key.code == sf::Keyboard::Return) {
                    // Validate and apply the date
                    int day = dayInput.empty() ? selectedDate.day : stoi(dayInput);
                    int month = monthInput.empty() ? selectedDate.month : stoi(monthInput);
                    int year = yearInput.empty() ? selectedDate.year : stoi(yearInput);
                    
                    // Clamp values
                    if (day < 1) day = 1;
                    if (day > 31) day = 31;
                    if (month < 1) month = 1;
                    if (month > 12) month = 12;
                    if (year < 2024) year = 2024;
                    if (year > 2025) year = 2025;
                    
                    // Adjust day for month
                    int daysInMonth[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
                    if (year % 4 == 0) daysInMonth[1] = 29;  // Leap year
                    if (day > daysInMonth[month - 1]) day = daysInMonth[month - 1];
                    
                    Date newDate(day, month, year);
                    
                    // Validate against route date range
                    if (newDate < MIN_ROUTE_DATE) {
                        newDate = MIN_ROUTE_DATE;
                        cout << "Date clamped to minimum: " << newDate.toString() << endl;
                    }
                    if (newDate > MAX_ROUTE_DATE) {
                        newDate = MAX_ROUTE_DATE;
                        cout << "Date clamped to maximum: " << newDate.toString() << endl;
                    }
                    
                    selectedDate = newDate;
                    dayInput = to_string(selectedDate.day);
                    monthInput = to_string(selectedDate.month);
                    yearInput = to_string(selectedDate.year);
                    activeDateField = DATE_NONE;
                    dateInputMode = false;
                    cout << "Date set to: " << selectedDate.toString() << endl;
                }
                // Escape to cancel
                else if (event.key.code == sf::Keyboard::Escape) {
                    dayInput = to_string(selectedDate.day);
                    monthInput = to_string(selectedDate.month);
                    yearInput = to_string(selectedDate.year);
                    activeDateField = DATE_NONE;
                    dateInputMode = false;
                }
            }
            
            if (event.type == sf::Event::MouseButtonPressed) {
                mousePressed = true;
                sf::Vector2i mousePixelPos(event.mouseButton.x, event.mouseButton.y);
                mousePos = sf::Vector2f(mousePixelPos.x, mousePixelPos.y);
                
                // Check if clicking on Origin dropdown items
                // Origin dropdown Y: TOP_BAR_HEIGHT + 15 + 25 + 18 + 28 = TOP_BAR_HEIGHT + 86
                if (originDropdownOpen) {
                    float dropdownY = TOP_BAR_HEIGHT + 15 + 25 + 18 + 28; // matches rendering calculation
                    float maxHeight = HEIGHT - dropdownY - 50;
                    int itemsToShow = (int)(maxHeight / 22);
                    if (itemsToShow > allPorts.getSize()) itemsToShow = allPorts.getSize();
                    if (itemsToShow > 15) itemsToShow = 15;
                    
                    for (int i = 0; i < itemsToShow && i < allPorts.getSize(); i++) {
                        if (mousePixelPos.x >= 10 && mousePixelPos.x < SIDEBAR_WIDTH - 10 &&
                            mousePixelPos.y >= dropdownY + i * 22 + 2 && mousePixelPos.y < dropdownY + (i + 1) * 22 + 2) {
                            selectedOrigin = allPorts[i];
                            originDropdownOpen = false;
                            break;
                        }
                    }
                }
                
                // Check if clicking on Destination dropdown items  
                // Dest dropdown Y: origin dropdown Y + 38 + 18 + 28 = origin + 84
                if (destDropdownOpen) {
                    float dropdownY = TOP_BAR_HEIGHT + 15 + 25 + 18 + 28 + 38 + 18 + 28; // matches rendering
                    float maxHeight = HEIGHT - dropdownY - 50;
                    int itemsToShow = (int)(maxHeight / 22);
                    if (itemsToShow > allPorts.getSize()) itemsToShow = allPorts.getSize();
                    if (itemsToShow > 15) itemsToShow = 15;
                    
                    for (int i = 0; i < itemsToShow && i < allPorts.getSize(); i++) {
                        if (mousePixelPos.x >= 10 && mousePixelPos.x < SIDEBAR_WIDTH - 10 &&
                            mousePixelPos.y >= dropdownY + i * 22 + 2 && mousePixelPos.y < dropdownY + (i + 1) * 22 + 2) {
                            selectedDestination = allPorts[i];
                            destDropdownOpen = false;
                            break;
                        }
                    }
                }

                // Check multi-leg dropdown selections
                if (stopDropdownOpen && stopDropdownY > 0) {
                    float dropdownY = stopDropdownY;
                    float maxHeight = HEIGHT - dropdownY - 50;
                    int itemsToShow = (int)(maxHeight / 22);
                    if (itemsToShow > allPorts.getSize()) itemsToShow = allPorts.getSize();

                    for (int i = 0; i < itemsToShow && i < allPorts.getSize(); i++) {
                        if (mousePixelPos.x >= 10 && mousePixelPos.x < SIDEBAR_WIDTH - 10 &&
                            mousePixelPos.y >= dropdownY + i * 22 + 2 && mousePixelPos.y < dropdownY + (i + 1) * 22 + 2) {
                            string candidate = allPorts[i];
                            bool isDuplicate = linkedListContains(itineraryStops, candidate);
                            if (!isDuplicate && candidate != selectedOrigin && candidate != selectedDestination) {
                                itineraryStops.append(candidate);
                            }
                            stopDropdownOpen = false;
                            break;
                        }
                    }
                }

                // Company filter dropdown - updated click detection for new layout
                if (companyDropdownOpen && companyBoxY > 0) {
                    float dropY = companyBoxY + 32; // Dropdown appears below the box
                    int maxVisible = min(10, companyOptions.getSize() + 1);
                    
                    for (int i = -1; i < companyOptions.getSize() && i < maxVisible - 1; i++) {
                        float rowY = dropY + 28 + (i + 1) * 28; // 28px header + 28px per row
                        if (mousePixelPos.x >= 10 && mousePixelPos.x < SIDEBAR_WIDTH - 10 &&
                            mousePixelPos.y >= rowY && mousePixelPos.y < rowY + 26) {
                            if (i == -1) {
                                selectedCompanyIndex = -1;
                                companyFilter = "";
                                routePrefs.filterByCompany = false;
                                routePrefs.preferredCompanies.clear();
                                useSubgraph = false;
                                filteredGraph = graph;
                                cout << "Company filter: All Companies" << endl;
                            } else if (i < companyOptions.getSize()) {
                                selectedCompanyIndex = i;
                                companyFilter = companyOptions[i];
                                routePrefs.filterByCompany = true;
                                routePrefs.preferredCompanies.clear();
                                routePrefs.preferredCompanies.push_back(companyFilter);
                                useSubgraph = true;
                                filteredGraph = graph.generateSubgraph(companyFilter, routePrefs.avoidPorts);
                                cout << "Company filter: " << companyFilter << endl;
                            }
                            companyDropdownOpen = false;
                            break;
                        }
                    }
                }
                
                // Check if clicking on Origin input box
                // Origin box Y: TOP_BAR_HEIGHT + 15 + 25 + 18 = TOP_BAR_HEIGHT + 58, height 28
                float originBoxY = TOP_BAR_HEIGHT + 15 + 25 + 18;
                if (mousePixelPos.x >= 10 && mousePixelPos.x < SIDEBAR_WIDTH - 10 &&
                    mousePixelPos.y >= originBoxY && mousePixelPos.y < originBoxY + 28) {
                    if (originDropdownOpen) {
                        closeAllDropdowns();
                    } else {
                        openDropdown(ORIGIN);
                    }
                }
                // Check if clicking on Destination input box
                // Dest box Y: originBoxY + 38 + 18 = originBoxY + 56, height 28
                float destBoxY = originBoxY + 38 + 18;
                if (activeDropdown != ORIGIN && mousePixelPos.x >= 10 && mousePixelPos.x < SIDEBAR_WIDTH - 10 &&
                    mousePixelPos.y >= destBoxY && mousePixelPos.y < destBoxY + 28) {
                    if (destDropdownOpen) {
                        closeAllDropdowns();
                    } else {
                        openDropdown(DESTINATION);
                    }
                }
                // Check if clicking on Date input box  
                // Date box Y: destBoxY + 38 + 18 = originBoxY + 114, height 28
                float dateBoxY = destBoxY + 38 + 18;
                if (activeDropdown == NONE && 
                    mousePixelPos.x >= 10 && mousePixelPos.x < SIDEBAR_WIDTH - 10 &&
                    mousePixelPos.y >= dateBoxY && mousePixelPos.y < dateBoxY + 28) {
                    if (datePickerOpen) {
                        closeAllDropdowns();
                        activeDateField = DATE_NONE;
                    } else {
                        openDropdown(DATE_PICKER);
                        // Initialize date input fields with current date
                        dayInput = to_string(selectedDate.day);
                        monthInput = to_string(selectedDate.month);
                        yearInput = to_string(selectedDate.year);
                        activeDateField = DATE_NONE;
                    }
                }
                // Multi-leg Add Stop button
                else if (addStopButtonY > 0 && mousePixelPos.x >= 10 && mousePixelPos.x < SIDEBAR_WIDTH - 10 &&
                         mousePixelPos.y >= addStopButtonY && mousePixelPos.y < addStopButtonY + 28) {
                    stopDropdownOpen = !stopDropdownOpen;
                    originDropdownOpen = false;
                    destDropdownOpen = false;
                    datePickerOpen = false;
                }
                else if (companyBoxY > 0 && mousePixelPos.x >= 10 && mousePixelPos.x < SIDEBAR_WIDTH - 10 &&
                         mousePixelPos.y >= companyBoxY && mousePixelPos.y < companyBoxY + 32) {
                    companyDropdownOpen = !companyDropdownOpen;
                    stopDropdownOpen = false;
                    originDropdownOpen = false;
                    destDropdownOpen = false;
                    datePickerOpen = false;
                }
                else if (avoidToggleY > 0 && mousePixelPos.x >= 10 && mousePixelPos.x < SIDEBAR_WIDTH - 10 &&
                         mousePixelPos.y >= avoidToggleY && mousePixelPos.y < avoidToggleY + 26) {
                    avoidCongestedPorts = !avoidCongestedPorts;
                    routePrefs.filterByPorts = avoidCongestedPorts;
                    routePrefs.avoidPorts.clear();
                    if (avoidCongestedPorts) {
                        DynamicArray<string> busyPorts = graph.getAllPorts();
                        int added = 0;
                        for (int i = 0; i < busyPorts.getSize() && added < 5; i++) {
                            if (!graph.hasVertex(busyPorts[i])) continue;
                            if (graph.getVertex(busyPorts[i]).dockQueue.size() > 0) {
                                routePrefs.avoidPorts.push_back(busyPorts[i]);
                                added++;
                            }
                        }
                    }
                }
                // Feature 15: Bidirectional Search Toggle click
                else if (bidirectionalToggleY > 0 && mousePixelPos.x >= 10 && mousePixelPos.x < SIDEBAR_WIDTH - 10 &&
                         mousePixelPos.y >= bidirectionalToggleY && mousePixelPos.y < bidirectionalToggleY + 26) {
                    useBidirectional = !useBidirectional;
                    cout << "Bidirectional Search: " << (useBidirectional ? "ON" : "OFF") << endl;
                }
                // Feature 11: Weather Filtering Toggle click
                else if (weatherToggleY > 0 && mousePixelPos.x >= 10 && mousePixelPos.x < SIDEBAR_WIDTH - 10 &&
                         mousePixelPos.y >= weatherToggleY && mousePixelPos.y < weatherToggleY + 26) {
                    filterByWeather = !filterByWeather;
                    routePrefs.filterByWeather = filterByWeather;
                    cout << "Weather Filtering: " << (filterByWeather ? "ON" : "OFF") << endl;
                }
                // Feature 18: Cargo Constraints Toggle click
                else if (cargoToggleY > 0 && mousePixelPos.x >= 10 && mousePixelPos.x < SIDEBAR_WIDTH - 10 &&
                         mousePixelPos.y >= cargoToggleY && mousePixelPos.y < cargoToggleY + 26) {
                    filterByCargo = !filterByCargo;
                    routePrefs.filterByCargo = filterByCargo;
                    routePrefs.cargoWeight = 100.0; // Default cargo weight
                    cout << "Cargo Constraints: " << (filterByCargo ? "ON" : "OFF") << endl;
                }
                // Check if clicking on "Find Routes" button
                // Calculate button position exactly as in rendering code
                // sidebarY calculation: TOP_BAR_HEIGHT + 15 + 25 + 18 + 38 + 18 + 38 + 18 + 38 + 38
                float buttonY = TOP_BAR_HEIGHT + 15 + 25 + 18 + 38 + 18 + 38 + 18 + 38 + 38;
                // Also check stored position (set during rendering)
                if (findButtonY > 0) {
                    buttonY = findButtonY;
                }

                // Check stop remove buttons
                bool removedStop = false;
                for (int i = 0; i < stopRemoveHitboxes.getSize() && i < stopRemoveIndices.getSize(); i++) {
                    sf::FloatRect bounds = stopRemoveHitboxes[i];
                    if (bounds.contains((float)mousePixelPos.x, (float)mousePixelPos.y)) {
                        itineraryStops.removeAt(stopRemoveIndices[i]);
                        removedStop = true;
                        break;
                    }
                }
                if (removedStop) {
                    continue;
                }
                
                if (mousePixelPos.x >= 10 && mousePixelPos.x < SIDEBAR_WIDTH - 10 &&
                    mousePixelPos.y >= buttonY && mousePixelPos.y < buttonY + 36) {
                    cout << "DEBUG: Find Routes button clicked!" << endl;

                    // Validate input first with error popup
                    bool validInput = true;
                    
                    // Check empty origin
                    if (selectedOrigin.empty()) {
                        errorPopup.show("Invalid Input", "Please select an origin port.\n\nClick on a port on the map\nor use the dropdown menu.", 4.0f);
                        validInput = false;
                    }
                    // Check empty destination
                    else if (selectedDestination.empty()) {
                        errorPopup.show("Invalid Input", "Please select a destination port.\n\nClick on a port on the map\nor use the dropdown menu.", 4.0f);
                        validInput = false;
                    }
                    // Check same port
                    else if (selectedOrigin == selectedDestination) {
                        errorPopup.show("Invalid Route", "Origin and destination cannot be the same port.\n\nPlease select different ports.", 4.0f);
                        validInput = false;
                    }
                    // Validate date
                    else {
                        DateValidation dateCheck = validateDate(selectedDate);
                        if (!dateCheck.isValid) {
                            errorPopup.show("Invalid Date", dateCheck.errorMessage + "\n\nPlease enter a valid date.", 4.0f);
                            validInput = false;
                        }
                    }
                    
                    if (!validInput) {
                        originDropdownOpen = false;
                        destDropdownOpen = false;
                        datePickerOpen = false;
                        continue; // Skip route finding
                    }

                    // Clear previous result
                    routeResult.clear();
                    routeResult.origin = selectedOrigin;
                    routeResult.destination = selectedDestination;
                    routeResult.dateStr = selectedDate.toString();
                    routeResult.algorithm = useDijkstra ? "Dijkstra (Lowest Cost)" : "A* (Shortest Time)";

                    cout << "\n=== FINDING ROUTE ===" << endl;
                    cout << "Origin: " << selectedOrigin << endl;
                    cout << "Destination: " << selectedDestination << endl;
                    cout << "Date: " << selectedDate.toString() << endl;

                    visitedNodes.clear();
                    Graph* graphToUse = useSubgraph ? &filteredGraph : &graph;

                    // Check ports exist in graph
                    if (!graphToUse->hasVertex(selectedOrigin)) {
                        errorPopup.show("Port Not Found", "Origin port '" + selectedOrigin + "' does not exist\nin the route network.", 4.0f);
                        routeSuccess = false;
                    } else if (!graphToUse->hasVertex(selectedDestination)) {
                        errorPopup.show("Port Not Found", "Destination port '" + selectedDestination + "' does not exist\nin the route network.", 4.0f);
                        routeSuccess = false;
                    } else {
                        cout << "Both ports found. Running pathfinding algorithm..." << endl;
                        
                        // Check route cache first (only for direct routes without stopovers)
                        bool cacheHit = false;
                        if (itineraryStops.size() == 0) {
                            RouteCacheKey cacheKey;
                            cacheKey.origin = selectedOrigin;
                            cacheKey.destination = selectedDestination;
                            cacheKey.dateStr = selectedDate.toString();
                            cacheKey.useDijkstra = useDijkstra;
                            cacheKey.companyFilter = companyFilter;
                            cacheKey.weatherFilter = filterByWeather;
                            
                            if (routeCache.lookup(cacheKey, computedPath)) {
                                cacheHit = true;
                                cout << "*** CACHE HIT - Using previously computed route ***" << endl;
                                
                                // Populate route result from cache
                                RouteQualityScore quality = calculateRouteQuality(computedPath);
                                routeResult.portCount = computedPath.path.size();
                                routeResult.totalCost = computedPath.totalCost;
                                routeResult.totalTime = computedPath.totalTime;
                                routeResult.layoverCharges = computedPath.totalLayoverCharges;
                                routeResult.legCount = 1;
                                
                                LinkedListNode<string>* node = computedPath.path.getHead();
                                while (node) {
                                    routeResult.pathPorts.push_back(node->data);
                                    node = node->next;
                                }
                                
                                dockingTimeline = graphToUse->simulateDocking(computedPath, "Voyage");
                                showDockingPanel = true;
                                routeSuccess = true;
                                showRouteResult = true;
                                
                                cout << "Quality Grade: " << quality.grade << " (cached)" << endl;
                            }
                        }
                        
                        if (!cacheHit) {
                        try {
                            clearPathInfo(computedPath);
                            routeResult.legCount = max(1, itineraryStops.size() + 1);

                            string currentStart = selectedOrigin;
                            Date currentDate = selectedDate;
                            bool failedLeg = false;
                            int legNumber = 1;

                            auto solveLeg = [&](const string& legEnd) {
                                if (failedLeg) return;
                                string legInfo = currentStart + " -> " + legEnd;
                                routeResult.legDetails.push_back(legInfo);
                                cout << "Leg " << legNumber << ": " << legInfo << endl;
                                
                                DynamicArray<string> legVisited;
                                Graph::PathInfo legResult;
                                if (useDijkstra) {
                                    legResult = graphToUse->dijkstra(currentStart, legEnd, currentDate, &legVisited, &routePrefs);
                                } else {
                                    legResult = graphToUse->aStar(currentStart, legEnd, currentDate, &legVisited, &routePrefs);
                                }
                                for (int i = 0; i < legVisited.getSize(); i++) {
                                    visitedNodes.push_back(legVisited[i]);
                                }
                                if (legResult.path.isEmpty()) {
                                    failedLeg = true;
                                    return;
                                }
                                appendPathInfo(computedPath, legResult, !computedPath.path.isEmpty());
                                DateTime arrival = getLastArrival(legResult, currentDate);
                                currentDate = arrival.date;
                                currentStart = legEnd;
                                legNumber++;
                            };

                            LinkedListNode<string>* legNode = itineraryStops.getHead();
                            while (legNode) {
                                solveLeg(legNode->data);
                                legNode = legNode->next;
                            }
                            solveLeg(selectedDestination);

                            if (!failedLeg && !computedPath.path.isEmpty()) {
                                // SUCCESS - Calculate route quality score
                                RouteQualityScore quality = calculateRouteQuality(computedPath);
                                
                                routeResult.portCount = computedPath.path.size();
                                routeResult.totalCost = computedPath.totalCost;
                                routeResult.totalTime = computedPath.totalTime;
                                routeResult.layoverCharges = computedPath.totalLayoverCharges;

                                LinkedListNode<string>* node = computedPath.path.getHead();
                                while (node) {
                                    routeResult.pathPorts.push_back(node->data);
                                    node = node->next;
                                }

                                // Cache the successful route
                                RouteCacheKey cacheKey;
                                cacheKey.origin = selectedOrigin;
                                cacheKey.destination = selectedDestination;
                                cacheKey.dateStr = selectedDate.toString();
                                cacheKey.useDijkstra = useDijkstra;
                                cacheKey.companyFilter = companyFilter;
                                cacheKey.weatherFilter = filterByWeather;
                                routeCache.store(cacheKey, computedPath);

                                dockingTimeline = graphToUse->simulateDocking(computedPath, "Voyage");
                                showDockingPanel = true;
                                routeSuccess = true;
                                showRouteResult = true;

                                cout << "\n*** ROUTE FOUND ***" << endl;
                                cout << "Quality Grade: " << quality.grade << " (" << (int)quality.overallScore << "/100)" << endl;
                                cout << "  Cost Score: " << (int)quality.costScore << "/100" << endl;
                                cout << "  Time Score: " << (int)quality.timeScore << "/100" << endl;
                                cout << "  Reliability: " << (int)quality.reliabilityScore << "/100" << endl;
                                cout << "========================\n" << endl;
                            } else {
                                // FAILED - Generate detailed error message with suggestions
                                clearPathInfo(computedPath);
                                
                                // Check if ports are connected at all
                                DynamicArray<string> reachable;
                                bool connected = arePortsConnected(*graphToUse, selectedOrigin, selectedDestination, reachable);
                                
                                string errorMsg = "";
                                string suggestion = "";
                                
                                if (!connected) {
                                    errorMsg = "No route exists between these ports.\n\n"
                                               "The ports are in disconnected regions\n"
                                               "of the shipping network.";
                                    suggestion = generateRouteErrorSuggestion(*graphToUse, selectedOrigin, 
                                                    selectedDestination, selectedDate, "DISCONNECTED");
                                } else {
                                    errorMsg = "No feasible route found for this date.\n\n"
                                               "Routes may exist on different dates\n"
                                               "or with different filter settings.";
                                    suggestion = generateRouteErrorSuggestion(*graphToUse, selectedOrigin, 
                                                    selectedDestination, selectedDate, "NO_ROUTE_DATE");
                                }
                                
                                if (!suggestion.empty()) {
                                    errorMsg += "\n\n" + suggestion;
                                }
                                
                                errorPopup.show("Route Not Found", errorMsg, 8.0f);
                                routeSuccess = false;

                                cout << "\n*** NO ROUTE FOUND ***" << endl;
                                cout << "Connected: " << (connected ? "Yes" : "No") << endl;
                                cout << "Reachable ports from origin: " << reachable.getSize() << endl;
                                cout << "========================\n" << endl;
                            }
                        } catch (const exception& e) {
                            errorPopup.show("Pathfinding Error", 
                                string("An error occurred during route calculation:\n\n") + e.what(), 6.0f);
                            routeSuccess = false;
                            cerr << "ERROR during pathfinding: " << e.what() << endl;
                        }
                        } // End of if (!cacheHit)
                    }
                    
                    animationStep = 0;
                    animationClock.restart();
                    
                    originDropdownOpen = false;
                    destDropdownOpen = false;
                    datePickerOpen = false;
                }
                // Check if clicking on date picker (overlay mode)
                if (datePickerOpen && datePickerY > 0) {
                    float pickerY = datePickerY;
                    float fieldY = pickerY + 30 * SCALE;
                    float fieldHeight = 32 * SCALE;
                    float dayWidth = 45 * SCALE;
                    float monthWidth = 45 * SCALE;
                    float yearWidth = 65 * SCALE;
                    float spacing = 8 * SCALE;
                    float startX = 15;
                    float monthX = startX + dayWidth + spacing * 2;
                    float yearX = monthX + monthWidth + spacing * 2;
                    float navY = pickerY + 75 * SCALE;
                    float btnWidth = 35 * SCALE;
                    float btnHeight = 26 * SCALE;
                    float todayBtnWidth = 60 * SCALE;
                    float todayX = 15 + (SIDEBAR_WIDTH - 30 - todayBtnWidth) / 2;
                    
                    // Check day field click
                    if (mousePixelPos.x >= startX && mousePixelPos.x < startX + dayWidth &&
                        mousePixelPos.y >= fieldY && mousePixelPos.y < fieldY + fieldHeight) {
                        activeDateField = DATE_DAY;
                        dayInput = "";  // Clear for new input
                        dateInputMode = true;
                    }
                    // Check month field click
                    else if (mousePixelPos.x >= monthX && mousePixelPos.x < monthX + monthWidth &&
                             mousePixelPos.y >= fieldY && mousePixelPos.y < fieldY + fieldHeight) {
                        activeDateField = DATE_MONTH;
                        monthInput = "";
                        dateInputMode = true;
                    }
                    // Check year field click
                    else if (mousePixelPos.x >= yearX && mousePixelPos.x < yearX + yearWidth &&
                             mousePixelPos.y >= fieldY && mousePixelPos.y < fieldY + fieldHeight) {
                        activeDateField = DATE_YEAR;
                        yearInput = "";
                        dateInputMode = true;
                    }
                    // Previous day button
                    else if (mousePixelPos.x >= 15 && mousePixelPos.x < 15 + btnWidth &&
                             mousePixelPos.y >= navY && mousePixelPos.y < navY + btnHeight) {
                        if (selectedDate > MIN_ROUTE_DATE) {
                            selectedDate.previousDay();
                            dayInput = to_string(selectedDate.day);
                            monthInput = to_string(selectedDate.month);
                            yearInput = to_string(selectedDate.year);
                            cout << "Date changed to: " << selectedDate.toString() << endl;
                        }
                        activeDateField = DATE_NONE;
                    }
                    // Next day button
                    else if (mousePixelPos.x >= SIDEBAR_WIDTH - 15 - btnWidth && mousePixelPos.x < SIDEBAR_WIDTH - 15 &&
                             mousePixelPos.y >= navY && mousePixelPos.y < navY + btnHeight) {
                        if (selectedDate < MAX_ROUTE_DATE) {
                            selectedDate.nextDay();
                            dayInput = to_string(selectedDate.day);
                            monthInput = to_string(selectedDate.month);
                            yearInput = to_string(selectedDate.year);
                            cout << "Date changed to: " << selectedDate.toString() << endl;
                        }
                        activeDateField = DATE_NONE;
                    }
                    // Today button
                    else if (mousePixelPos.x >= todayX && mousePixelPos.x < todayX + todayBtnWidth &&
                             mousePixelPos.y >= navY && mousePixelPos.y < navY + btnHeight) {
                        // Set to a default "today" date within range (use middle of range)
                        selectedDate = Date(15, 12, 2024);  // Default middle date
                        dayInput = to_string(selectedDate.day);
                        monthInput = to_string(selectedDate.month);
                        yearInput = to_string(selectedDate.year);
                        activeDateField = DATE_NONE;
                        cout << "Date reset to: " << selectedDate.toString() << endl;
                    }
                    // Click outside picker area closes it
                    else if (mousePixelPos.y > pickerY + 140 * SCALE || mousePixelPos.y < pickerY ||
                             mousePixelPos.x < 10 || mousePixelPos.x > SIDEBAR_WIDTH - 10) {
                        closeAllDropdowns();
                        activeDateField = DATE_NONE;
                        dateInputMode = false;
                    }
                }
                
                // Close any dropdown when clicking outside sidebar area
                if (activeDropdown != NONE && mousePixelPos.x > SIDEBAR_WIDTH) {
                    closeAllDropdowns();
                }
                
                // Check if clicking on algorithm preference buttons (new card-style buttons)
                // These are positioned after the Multi-leg section, around Y = 310-360 relative to top
                // Left button = Lowest Cost, Right button = Shortest Time
                else if (companyBoxY > 0) {
                    // Algorithm card is about 85px above companyBoxY
                    float algoCardY = companyBoxY - 85;
                    float halfWidth = (SIDEBAR_WIDTH - 24) / 2;
                    
                    // Left half - Lowest Cost
                    if (mousePixelPos.x >= 12 && mousePixelPos.x < 12 + halfWidth &&
                        mousePixelPos.y >= algoCardY && mousePixelPos.y < algoCardY + 50) {
                        useDijkstra = true;
                        cout << "Algorithm: Dijkstra (Lowest Cost)" << endl;
                    }
                    // Right half - Shortest Time
                    else if (mousePixelPos.x >= 12 + halfWidth && mousePixelPos.x < SIDEBAR_WIDTH - 12 &&
                             mousePixelPos.y >= algoCardY && mousePixelPos.y < algoCardY + 50) {
                        useDijkstra = false;
                        cout << "Algorithm: A* (Shortest Time)" << endl;
                    }
                }
                // Check if clicking on Help button in navigation
                else if (mousePixelPos.x >= 400 && mousePixelPos.x < 480 &&
                         mousePixelPos.y >= 0 && mousePixelPos.y < TOP_BAR_HEIGHT) {
                    showHelp = !showHelp;
                }
                // Check if clicking in canvas area (port selection)
                else if (mousePixelPos.x >= SIDEBAR_WIDTH && mousePixelPos.x < WIDTH - RIGHT_PANEL_WIDTH &&
                         mousePixelPos.y >= TOP_BAR_HEIGHT && mousePixelPos.y < HEIGHT - BOTTOM_BAR_HEIGHT) {
                    
                    // Convert to canvas coordinates
                    sf::Vector2f canvasMousePos = window.mapPixelToCoords(mousePixelPos, canvasView);
                    
                    // Check if clicking on a port
                    for (int i = 0; i < allPorts.getSize(); i++) {
                        sf::Vector2f portPos = graph.getVertex(allPorts[i]).pos;
                        float dx = canvasMousePos.x - portPos.x;
                        float dy = canvasMousePos.y - portPos.y;
                        float dist = sqrt(dx * dx + dy * dy);

                        if (dist < 20) {
                            // RIGHT-CLICK: Toggle avoid port
                            if (event.mouseButton.button == sf::Mouse::Right) {
                                bool isCurrentlyAvoided = false;
                                int avoidIndex = -1;
                                for (int ap = 0; ap < routePrefs.avoidPorts.getSize(); ap++) {
                                    if (routePrefs.avoidPorts[ap] == allPorts[i]) {
                                        isCurrentlyAvoided = true;
                                        avoidIndex = ap;
                                        break;
                                    }
                                }
                                
                                if (isCurrentlyAvoided) {
                                    // Remove from avoided ports
                                    DynamicArray<string> newAvoidPorts;
                                    for (int ap = 0; ap < routePrefs.avoidPorts.getSize(); ap++) {
                                        if (ap != avoidIndex) {
                                            newAvoidPorts.push_back(routePrefs.avoidPorts[ap]);
                                        }
                                    }
                                    routePrefs.avoidPorts = newAvoidPorts;
                                    cout << "Un-avoided port: " << allPorts[i] << endl;
                                } else {
                                    // Add to avoided ports
                                    routePrefs.avoidPorts.push_back(allPorts[i]);
                                    routePrefs.filterByPorts = true;
                                    cout << "Avoiding port: " << allPorts[i] << endl;
                                }
                            }
                            // LEFT-CLICK: Select origin/destination
                            else {
                                if (selectedOrigin == "") {
                                    selectedOrigin = allPorts[i];
                                }
                                else if (selectedDestination == "") {
                                    selectedDestination = allPorts[i];
                                }
                                else {
                                    selectedOrigin = allPorts[i];
                                    selectedDestination = "";
                                }
                            }
                            originDropdownOpen = false;
                            destDropdownOpen = false;
                            break;
                        }
                    }
                }
                // Close dropdowns if clicking outside
                else {
                    originDropdownOpen = false;
                    destDropdownOpen = false;
                    datePickerOpen = false;
                }
            }
            
            if (event.type == sf::Event::MouseButtonReleased) {
                mousePressed = false;
            }
            
            if (event.type == sf::Event::KeyPressed) {
                // F11: Toggle fullscreen
                if (event.key.code == sf::Keyboard::F11) {
                    isFullscreen = !isFullscreen;
                    if (isFullscreen) {
                        window.create(sf::VideoMode::getDesktopMode(), "OceanRoute Nav - Maritime Route Visualizer", sf::Style::Fullscreen);
                        layout = calculateLayout(desktop.width, desktop.height);
                        cout << "Entering fullscreen: " << desktop.width << "x" << desktop.height << endl;
                    } else {
                        window.create(sf::VideoMode(1280, 800), "OceanRoute Nav - Maritime Route Visualizer", sf::Style::Default);
                        layout = calculateLayout(1280, 800);
                        cout << "Exiting fullscreen: 1280x800" << endl;
                    }
                    
                    // Update all dimensions including scale factors
                    WIDTH = layout.WIDTH;
                    HEIGHT = layout.HEIGHT;
                    SIDEBAR_WIDTH = layout.SIDEBAR_WIDTH;
                    RIGHT_PANEL_WIDTH = layout.RIGHT_PANEL_WIDTH;
                    TOP_BAR_HEIGHT = layout.TOP_BAR_HEIGHT;
                    BOTTOM_BAR_HEIGHT = layout.BOTTOM_BAR_HEIGHT;
                    CANVAS_WIDTH = layout.CANVAS_WIDTH;
                    CANVAS_HEIGHT = layout.CANVAS_HEIGHT;
                    BASE_FONT_SIZE = layout.BASE_FONT_SIZE;
                    SCALE = layout.SCALE;
                    FONT_SCALE = layout.FONT_SCALE;
                    
                    cout << "UI Scale: " << SCALE << ", Font Scale: " << FONT_SCALE << endl;
                    
                    // Update canvas view
                    canvasView.setSize((float)CANVAS_WIDTH, (float)CANVAS_HEIGHT);
                    canvasView.setViewport(sf::FloatRect(
                        (float)SIDEBAR_WIDTH / WIDTH,
                        (float)TOP_BAR_HEIGHT / HEIGHT,
                        (float)CANVAS_WIDTH / WIDTH,
                        (float)CANVAS_HEIGHT / HEIGHT
                    ));
                    
                    window.setFramerateLimit(60);
                }
                if (event.key.code == sf::Keyboard::H) {
                    showHelp = !showHelp;
                }
                if (event.key.code == sf::Keyboard::I) {
                    // Toggle Dijkstra info when path is found
                    if (!computedPath.path.isEmpty()) {
                        showDijkstraInfo = !showDijkstraInfo;
                    }
                }
                if (event.key.code == sf::Keyboard::Escape) {
                    // If in fullscreen with no popups open, exit fullscreen first
                    if (isFullscreen && !showRouteResult && !originDropdownOpen && 
                        !destDropdownOpen && !datePickerOpen && !companyDropdownOpen && !stopDropdownOpen) {
                        // Exit fullscreen
                        isFullscreen = false;
                        window.create(sf::VideoMode(1280, 800), "OceanRoute Nav - Maritime Route Visualizer", sf::Style::Default);
                        layout = calculateLayout(1280, 800);
                        WIDTH = layout.WIDTH;
                        HEIGHT = layout.HEIGHT;
                        SIDEBAR_WIDTH = layout.SIDEBAR_WIDTH;
                        RIGHT_PANEL_WIDTH = layout.RIGHT_PANEL_WIDTH;
                        TOP_BAR_HEIGHT = layout.TOP_BAR_HEIGHT;
                        BOTTOM_BAR_HEIGHT = layout.BOTTOM_BAR_HEIGHT;
                        CANVAS_WIDTH = layout.CANVAS_WIDTH;
                        CANVAS_HEIGHT = layout.CANVAS_HEIGHT;
                        SCALE = layout.SCALE;
                        FONT_SCALE = layout.FONT_SCALE;
                        canvasView.setSize((float)CANVAS_WIDTH, (float)CANVAS_HEIGHT);
                        canvasView.setViewport(sf::FloatRect(
                            (float)SIDEBAR_WIDTH / WIDTH,
                            (float)TOP_BAR_HEIGHT / HEIGHT,
                            (float)CANVAS_WIDTH / WIDTH,
                            (float)CANVAS_HEIGHT / HEIGHT
                        ));
                        window.setFramerateLimit(60);
                        cout << "Exiting fullscreen via Escape" << endl;
                    }
                    // Close any open popups
                    else if (showRouteResult) {
                        showRouteResult = false;
                    }
                    if (showDijkstraInfo) {
                        showDijkstraInfo = false;
                    }
                    if (showHelp) {
                        showHelp = false;
                    }
                }
                if (event.key.code == sf::Keyboard::D) {
                    useDijkstra = true;
                }
                if (event.key.code == sf::Keyboard::A) {
                    useDijkstra = false;
                }
                if (event.key.code == sf::Keyboard::B) {
                    // Book route
                    if (selectedOrigin != "" && selectedDestination != "") {
                        visitedNodes.clear();
                        Graph* graphToUse = useSubgraph ? &filteredGraph : &graph;
                        
                        // Update route preferences with current UI state
                        routePrefs.filterByWeather = filterByWeather;
                        routePrefs.maxWeatherRisk = maxWeatherRisk;
                        routePrefs.filterByCargo = filterByCargo;
                        routePrefs.cargoWeight = cargoWeight;
                        
                        // Feature 15: Use bidirectional search if enabled
                        if (useBidirectional) {
                            computedPath = graphToUse->bidirectionalSearch(selectedOrigin, selectedDestination,
                                selectedDate, &visitedNodes, &routePrefs);
                        }
                        else if (useDijkstra) {
                            computedPath = graphToUse->dijkstra(selectedOrigin, selectedDestination,
                                selectedDate, &visitedNodes, &routePrefs);
                            // Auto-show Dijkstra info if path found
                            if (!computedPath.path.isEmpty()) {
                                showDijkstraInfo = true;
                            }
                        }
                        else {
                            computedPath = graphToUse->aStar(selectedOrigin, selectedDestination,
                                selectedDate, &visitedNodes, &routePrefs);
                        }
                        animationStep = 0;
                        animationClock.restart();
                        
                        // Feature 17: Start ship simulation if path found
                        if (!computedPath.path.isEmpty()) {
                            shipSim.stop();
                            showSimulationControls = true;
                        }
                    }
                }
                if (event.key.code == sf::Keyboard::F) {
                    // Toggle subgraph filter
                    useSubgraph = !useSubgraph;
                    if (useSubgraph && !companyFilter.empty()) {
                        DynamicArray<string> emptyExclude;
                        filteredGraph = graph.generateSubgraph(companyFilter, emptyExclude);
                    }
                    else {
                        filteredGraph = graph;
                    }
                }
                if (event.key.code == sf::Keyboard::P) {
                    // Toggle port filtering (example: avoid a port)
                    // This is a simple toggle - in a full implementation, you'd have a UI to select ports
                    routePrefs.filterByPorts = !routePrefs.filterByPorts;
                }
                // Feature 15: Toggle Bidirectional Search
                if (event.key.code == sf::Keyboard::Num2) {
                    useBidirectional = !useBidirectional;
                    cout << "Bidirectional Search: " << (useBidirectional ? "ON" : "OFF") << endl;
                }
                // Feature 11: Toggle Weather Filtering
                if (event.key.code == sf::Keyboard::W) {
                    filterByWeather = !filterByWeather;
                    routePrefs.filterByWeather = filterByWeather;
                    routePrefs.maxWeatherRisk = maxWeatherRisk;
                    cout << "Weather Filtering: " << (filterByWeather ? "ON" : "OFF");
                    if (filterByWeather) {
                        cout << " (max risk: " << maxWeatherRisk << ")";
                    }
                    cout << endl;
                }
                // Adjust weather risk threshold (+ and - keys)
                if (event.key.code == sf::Keyboard::Add || event.key.code == sf::Keyboard::Equal) {
                    if (maxWeatherRisk < 5) {
                        maxWeatherRisk++;
                        routePrefs.maxWeatherRisk = maxWeatherRisk;
                        cout << "Weather risk threshold increased to: " << maxWeatherRisk << " (" << getWeatherDescription(maxWeatherRisk) << ")" << endl;
                    }
                }
                if (event.key.code == sf::Keyboard::Subtract || event.key.code == sf::Keyboard::Dash) {
                    if (maxWeatherRisk > 0) {
                        maxWeatherRisk--;
                        routePrefs.maxWeatherRisk = maxWeatherRisk;
                        cout << "Weather risk threshold decreased to: " << maxWeatherRisk << " (" << getWeatherDescription(maxWeatherRisk) << ")" << endl;
                    }
                }
                // Feature 18: Toggle Cargo Constraints
                if (event.key.code == sf::Keyboard::G) {
                    filterByCargo = !filterByCargo;
                    cout << "Cargo Constraints: " << (filterByCargo ? "ON" : "OFF") << endl;
                }
                // Feature 17: Ship Simulation Controls
                if (event.key.code == sf::Keyboard::S) {
                    if (!computedPath.path.isEmpty()) {
                        if (!shipSim.isActive) {
                            shipSim.start();
                            cout << "Ship Simulation: STARTED (Speed: " << shipSim.speed << "x)" << endl;
                        } else {
                            shipSim.togglePause();
                            cout << "Ship Simulation: " << (shipSim.isPaused ? "PAUSED" : "RESUMED") << endl;
                        }
                    }
                }
                if (event.key.code == sf::Keyboard::X) {
                    shipSim.stop();
                    cout << "Ship Simulation: STOPPED" << endl;
                }
                // Ship speed controls [ and ]
                if (event.key.code == sf::Keyboard::LBracket) {
                    // Decrease ship speed
                    shipSim.setSpeed(shipSim.speed - 0.25f);
                    cout << "Ship Speed: " << shipSim.speed << "x" << endl;
                }
                if (event.key.code == sf::Keyboard::RBracket) {
                    // Increase ship speed
                    shipSim.setSpeed(shipSim.speed + 0.25f);
                    cout << "Ship Speed: " << shipSim.speed << "x" << endl;
                }
                if (event.key.code == sf::Keyboard::C) {
                    // Clear selection
                    selectedOrigin = "";
                    selectedDestination = "";
                    computedPath = Graph::PathInfo();
                    visitedNodes.clear();
                    shipSim.stop();
                    dockingTimeline.clear();
                }
                // Export route details to console (E key)
                if (event.key.code == sf::Keyboard::E) {
                    if (!computedPath.path.isEmpty()) {
                        cout << "\n========== ROUTE EXPORT ==========" << endl;
                        cout << "Origin: " << selectedOrigin << endl;
                        cout << "Destination: " << selectedDestination << endl;
                        cout << "Date: " << selectedDate.toString() << endl;
                        cout << "\n--- PATH DETAILS ---" << endl;
                        
                        LinkedListNode<string>* pathNode = computedPath.path.getHead();
                        LinkedListNode<Edge>* edgeNode = computedPath.edges.getHead();
                        LinkedListNode<double>* layoverNode = computedPath.layoverTimes.getHead();
                        int legNum = 1;
                        
                        while (pathNode && pathNode->next && edgeNode) {
                            cout << "LEG " << legNum << ": " << pathNode->data << " -> " << pathNode->next->data << endl;
                            cout << "  Company: " << edgeNode->data.company << endl;
                            cout << "  Date: " << edgeNode->data.date.toString() << endl;
                            cout << "  Departure: " << edgeNode->data.depart.toString() << endl;
                            cout << "  Arrival: " << edgeNode->data.arrive.toString() << endl;
                            cout << "  Cost: $" << (int)edgeNode->data.cost << endl;
                            cout << "  Weather: " << getWeatherDescription(edgeNode->data.weatherRisk) << endl;
                            if (layoverNode && layoverNode->data > 0) {
                                cout << "  Layover at next port: " << (int)layoverNode->data << " hours" << endl;
                            }
                            cout << endl;
                            
                            pathNode = pathNode->next;
                            edgeNode = edgeNode->next;
                            if (layoverNode) layoverNode = layoverNode->next;
                            legNum++;
                        }
                        
                        cout << "--- SUMMARY ---" << endl;
                        cout << "Total Cost: $" << (int)computedPath.totalCost << endl;
                        cout << "Total Time: " << (int)computedPath.totalTime << " hours" << endl;
                        cout << "Layover Charges: $" << (int)computedPath.totalLayoverCharges << endl;
                        cout << "================================\n" << endl;
                    } else {
                        cout << "No route to export. Find a route first." << endl;
                    }
                }
                if (event.key.code == sf::Keyboard::T) {
                    showAlgorithmTimeline = !showAlgorithmTimeline;
                    advancedVisualizationMode = showAlgorithmTimeline;
                    if (showAlgorithmTimeline) {
                        algorithmTimelineIndex = visitedNodes.getSize();
                    }
                }
                if (event.key.code == sf::Keyboard::L) {
                    showLegend = !showLegend;
                    cout << "Legend: " << (showLegend ? "ON" : "OFF") << endl;
                }
                if (showAlgorithmTimeline && event.key.code == sf::Keyboard::Comma) {
                    if (algorithmTimelineIndex > 0) algorithmTimelineIndex--;
                }
                if (showAlgorithmTimeline && event.key.code == sf::Keyboard::Period) {
                    if (algorithmTimelineIndex < visitedNodes.getSize()) algorithmTimelineIndex++;
                }
                // LEFT arrow: previous day (with bounds check)
                if (event.key.code == sf::Keyboard::Left) {
                    if (selectedDate > MIN_ROUTE_DATE) {
                        selectedDate.previousDay();
                        cout << "Date: " << selectedDate.toString() << endl;
                    }
                }
                // RIGHT arrow: next day (with bounds check)
                if (event.key.code == sf::Keyboard::Right) {
                    if (selectedDate < MAX_ROUTE_DATE) {
                        selectedDate.nextDay();
                        cout << "Date: " << selectedDate.toString() << endl;
                    }
                }
                // HOME: jump to earliest available date
                if (event.key.code == sf::Keyboard::Home) {
                    selectedDate = MIN_ROUTE_DATE;
                    cout << "Date set to earliest: " << selectedDate.toString() << endl;
                }
                // END: jump to latest available date
                if (event.key.code == sf::Keyboard::End) {
                    selectedDate = MAX_ROUTE_DATE;
                    cout << "Date set to latest: " << selectedDate.toString() << endl;
                }
            }
        }

        // Update animation / timeline playback
        if (showAlgorithmTimeline) {
            if (algorithmTimelineIndex > visitedNodes.getSize()) {
                algorithmTimelineIndex = visitedNodes.getSize();
            }
            animationStep = algorithmTimelineIndex;
        }
        else {
        if (animationClock.getElapsedTime().asMilliseconds() > 500) {
            if (animationStep < visitedNodes.getSize()) {
                animationStep++;
            }
            animationClock.restart();
            }
            algorithmTimelineIndex = animationStep;
        }

        // Render - Professional Three-Panel Layout
        window.clear(UITheme::DeepOceanBlue);
        
        // ==================== TOP NAVIGATION BAR ====================
        sf::RectangleShape topBar(sf::Vector2f((float)WIDTH, (float)TOP_BAR_HEIGHT));
        topBar.setPosition(0, 0);
        topBar.setFillColor(UITheme::PanelBackground);
        window.draw(topBar);
        
        // Logo and Title - scaled for fullscreen
        sf::Text title;
        title.setFont(font);
        title.setString("OceanRoute Nav");
        title.setCharacterSize(scaledFont(22, FONT_SCALE));
        title.setFillColor(UITheme::MaritimeTeal);
        sf::FloatRect titleBounds = title.getLocalBounds();
        title.setPosition(15 * SCALE, (TOP_BAR_HEIGHT - titleBounds.height) / 2);
        window.draw(title);
        
        // Navigation buttons - clickable with hover effects
        const char* navItems[] = {"Home", "Routes", "Ports", "Help"};
        float navX = 200 * SCALE;
        float navSpacing = 100 * SCALE;
        for (int i = 0; i < 4; i++) {
            bool navHovered = (mousePos.x >= navX - 5 && mousePos.x < navX + 90 * SCALE &&
                              mousePos.y >= 0 && mousePos.y < TOP_BAR_HEIGHT);
            sf::Text navText;
            navText.setFont(font);
            navText.setString(navItems[i]);
            navText.setCharacterSize(scaledFont(14, FONT_SCALE));
            navText.setFillColor(navHovered ? UITheme::MaritimeTeal : UITheme::TextSecondary);
            sf::FloatRect navBounds = navText.getLocalBounds();
            navText.setPosition(navX, (TOP_BAR_HEIGHT - navBounds.height) / 2);
            window.draw(navText);
            
            navX += navSpacing;
        }
        
        // ==================== LEFT SIDEBAR ====================
        sf::RectangleShape leftSidebar(sf::Vector2f((float)SIDEBAR_WIDTH, (float)(HEIGHT - TOP_BAR_HEIGHT - BOTTOM_BAR_HEIGHT)));
        leftSidebar.setPosition(0, (float)TOP_BAR_HEIGHT);
        leftSidebar.setFillColor(UITheme::PanelBackground);
        window.draw(leftSidebar);
        
        // Scaled dimensions for sidebar elements
        float sideMargin = 15 * SCALE;
        float inputHeight = 32 * SCALE;
        float labelSpacing = 22 * SCALE;
        float inputSpacing = 45 * SCALE;
        
        // Sidebar Section: Route Search - scaled for fullscreen
        float sidebarY = TOP_BAR_HEIGHT + 20 * SCALE;
        sf::Text sectionTitle;
        sectionTitle.setFont(font);
        sectionTitle.setCharacterSize(scaledFont(15, FONT_SCALE));
        sectionTitle.setFillColor(UITheme::MaritimeTeal);
        sectionTitle.setString("ROUTE SEARCH");
        sectionTitle.setPosition(sideMargin, sidebarY);
        window.draw(sectionTitle);
        sidebarY += 30 * SCALE;
        
        // Origin Port Label - scaled
        sf::Text originLabel;
        originLabel.setFont(font);
        originLabel.setCharacterSize(scaledFont(12, FONT_SCALE));
        originLabel.setFillColor(UITheme::TextSecondary);
        originLabel.setString("Origin:");
        originLabel.setPosition(sideMargin, sidebarY);
        window.draw(originLabel);
        sidebarY += labelSpacing;
        
        // Origin Port Input Box - clickable with hover effect
        sf::RectangleShape originBox(sf::Vector2f(SIDEBAR_WIDTH - 2 * sideMargin, inputHeight));
        originBox.setPosition(sideMargin, sidebarY);
        bool originHovered = (mousePos.x >= sideMargin && mousePos.x < SIDEBAR_WIDTH - sideMargin &&
                              mousePos.y >= sidebarY && mousePos.y < sidebarY + inputHeight);
        originBox.setFillColor(originHovered ? sf::Color(35, 50, 75, 255) : UITheme::InputBackground);
        originBox.setOutlineThickness(originDropdownOpen ? 2 : 1);
        originBox.setOutlineColor(originDropdownOpen ? UITheme::MaritimeTeal : UITheme::InputBorder);
        window.draw(originBox);
        
        sf::Text originText;
        originText.setFont(font);
        originText.setCharacterSize(scaledFont(13, FONT_SCALE));
        originText.setFillColor(UITheme::TextPrimary);
        string originStr = selectedOrigin.empty() ? "Select..." : selectedOrigin;
        originText.setString(originStr);
        // Truncate if too long
        sf::FloatRect textBounds = originText.getLocalBounds();
        if (textBounds.width > SIDEBAR_WIDTH - 4 * sideMargin) {
            originStr = originStr.substr(0, 15) + "...";
            originText.setString(originStr);
        }
        originText.setPosition(sideMargin + 5, sidebarY + (inputHeight - textBounds.height) / 2);
        window.draw(originText);
        
        // Draw dropdown arrow
        sf::Text arrow;
        arrow.setFont(font);
        arrow.setString(originDropdownOpen ? "▲" : "▼");
        arrow.setCharacterSize(scaledFont(10, FONT_SCALE));
        arrow.setFillColor(UITheme::TextSecondary);
        arrow.setPosition(SIDEBAR_WIDTH - sideMargin - 15, sidebarY + inputHeight / 3);
        window.draw(arrow);
        
        // Origin dropdown will be drawn at the end of sidebar (for proper z-order)
        sidebarY += inputSpacing;
        
        // Destination Port Label - scaled
        sf::Text destLabel;
        destLabel.setFont(font);
        destLabel.setCharacterSize(scaledFont(12, FONT_SCALE));
        destLabel.setFillColor(UITheme::TextSecondary);
        destLabel.setString("Destination:");
        destLabel.setPosition(sideMargin, sidebarY);
        window.draw(destLabel);
        sidebarY += labelSpacing;
        
        // Destination Port Input Box - clickable with hover effect
        sf::RectangleShape destBox(sf::Vector2f(SIDEBAR_WIDTH - 2 * sideMargin, inputHeight));
        destBox.setPosition(sideMargin, sidebarY);
        bool destHovered = (mousePos.x >= sideMargin && mousePos.x < SIDEBAR_WIDTH - sideMargin &&
                           mousePos.y >= sidebarY && mousePos.y < sidebarY + inputHeight);
        destBox.setFillColor(destHovered ? sf::Color(35, 50, 75, 255) : UITheme::InputBackground);
        destBox.setOutlineThickness(destDropdownOpen ? 2 : 1);
        destBox.setOutlineColor(destDropdownOpen ? UITheme::MaritimeTeal : UITheme::InputBorder);
        window.draw(destBox);
        
        sf::Text destText;
        destText.setFont(font);
        destText.setCharacterSize(scaledFont(13, FONT_SCALE));
        destText.setFillColor(UITheme::TextPrimary);
        string destStr = selectedDestination.empty() ? "Select..." : selectedDestination;
        destText.setString(destStr);
        // Truncate if too long
        sf::FloatRect destBounds = destText.getLocalBounds();
        if (destBounds.width > SIDEBAR_WIDTH - 4 * sideMargin) {
            destStr = destStr.substr(0, 15) + "...";
            destText.setString(destStr);
        }
        destText.setPosition(sideMargin + 5, sidebarY + (inputHeight - destBounds.height) / 2);
        window.draw(destText);
        
        // Draw dropdown arrow
        arrow.setString(destDropdownOpen ? "▲" : "▼");
        arrow.setPosition(SIDEBAR_WIDTH - sideMargin - 15, sidebarY + inputHeight / 3);
        window.draw(arrow);
        
        // Destination dropdown will be drawn at the end of sidebar (for proper z-order)
        sidebarY += inputSpacing;
        
        // Date Input - clickable with hover effect
        sf::Text dateLabel;
        dateLabel.setFont(font);
        dateLabel.setCharacterSize(scaledFont(12, FONT_SCALE));
        dateLabel.setFillColor(UITheme::TextSecondary);
        dateLabel.setString("Date:");
        dateLabel.setPosition(sideMargin, sidebarY);
        window.draw(dateLabel);
        sidebarY += labelSpacing;
        
        sf::RectangleShape dateBox(sf::Vector2f(SIDEBAR_WIDTH - 2 * sideMargin, inputHeight));
        dateBox.setPosition(sideMargin, sidebarY);
        bool dateHovered = (mousePos.x >= sideMargin && mousePos.x < SIDEBAR_WIDTH - sideMargin &&
                            mousePos.y >= sidebarY && mousePos.y < sidebarY + inputHeight);
        dateBox.setFillColor(dateHovered ? sf::Color(35, 50, 75, 255) : UITheme::InputBackground);
        dateBox.setOutlineThickness(datePickerOpen ? 2 : 1);
        dateBox.setOutlineColor(datePickerOpen ? UITheme::MaritimeTeal : UITheme::InputBorder);
        window.draw(dateBox);
        
        sf::Text dateText;
        dateText.setFont(font);
        dateText.setCharacterSize(scaledFont(13, FONT_SCALE));
        dateText.setFillColor(UITheme::TextPrimary);
        dateText.setString(selectedDate.toString());
        sf::FloatRect dateBounds = dateText.getLocalBounds();
        dateText.setPosition(sideMargin + 5, sidebarY + (inputHeight - dateBounds.height) / 2);
        window.draw(dateText);
        
        // Store date picker Y position for overlay rendering
        datePickerY = sidebarY + inputHeight;
        
        // Date picker will be drawn in the DROPDOWN OVERLAYS section at the end
        // This prevents overlapping with Find Routes button
        
        sidebarY += inputSpacing;
        
        // Find Routes Button - interactive with hover effect
        float buttonHeight = 42 * SCALE;
        findButtonY = sidebarY; // Store for click detection
        sf::RectangleShape findButton(sf::Vector2f(SIDEBAR_WIDTH - 2 * sideMargin, buttonHeight));
        findButton.setPosition(sideMargin, sidebarY);
        bool buttonHovered = (mousePos.x >= sideMargin && mousePos.x < SIDEBAR_WIDTH - sideMargin &&
                             mousePos.y >= sidebarY && mousePos.y < sidebarY + buttonHeight);
        bool buttonEnabled = (!selectedOrigin.empty() && !selectedDestination.empty());
        findButton.setFillColor(buttonEnabled ? 
            (buttonHovered ? UITheme::ButtonHover : UITheme::ButtonDefault) : 
            sf::Color(50, 50, 50, 150));
        findButton.setOutlineThickness(buttonHovered && buttonEnabled ? 2 : 1);
        findButton.setOutlineColor(buttonEnabled ? UITheme::MaritimeTeal : UITheme::StormGray);
        window.draw(findButton);
        
        sf::Text findButtonText;
        findButtonText.setFont(font);
        findButtonText.setCharacterSize(scaledFont(15, FONT_SCALE));
        findButtonText.setFillColor(buttonEnabled ? UITheme::ArcticWhite : UITheme::TextMuted);
        findButtonText.setString("Find Routes");
        sf::FloatRect buttonTextBounds = findButtonText.getLocalBounds();
        findButtonText.setPosition(sideMargin + (SIDEBAR_WIDTH - 2 * sideMargin - buttonTextBounds.width) / 2, 
                                  sidebarY + (buttonHeight - buttonTextBounds.height) / 2);
        window.draw(findButtonText);
        sidebarY += 55 * SCALE;

        // Multi-leg routing section
        multiLegSectionY = sidebarY;
        sf::Text multiLegTitle;
        multiLegTitle.setFont(font);
        multiLegTitle.setCharacterSize(12);
        multiLegTitle.setFillColor(UITheme::MaritimeTeal);
        multiLegTitle.setString("MULTI-LEG ROUTE");
        multiLegTitle.setPosition(10, sidebarY);
        window.draw(multiLegTitle);
        sidebarY += 22;

        sf::Text multiLegHint;
        multiLegHint.setFont(font);
        multiLegHint.setCharacterSize(9);
        multiLegHint.setFillColor(UITheme::TextSecondary);
        multiLegHint.setString("Add intermediate ports to force stopovers.");
        multiLegHint.setPosition(10, sidebarY);
        window.draw(multiLegHint);
        sidebarY += 18;

        addStopButtonY = sidebarY;
        sf::RectangleShape addStopBtn(sf::Vector2f(SIDEBAR_WIDTH - 20, 28));
        bool addStopHovered = (mousePos.x >= 10 && mousePos.x < SIDEBAR_WIDTH - 10 &&
                               mousePos.y >= sidebarY && mousePos.y < sidebarY + 28);
        addStopBtn.setPosition(10, sidebarY);
        addStopBtn.setFillColor(addStopHovered ? UITheme::ButtonHover : UITheme::ButtonDefault);
        addStopBtn.setOutlineThickness(stopDropdownOpen ? 2 : 1);
        addStopBtn.setOutlineColor(UITheme::MaritimeTeal);
        window.draw(addStopBtn);

        sf::Text addStopLabel;
        addStopLabel.setFont(font);
        addStopLabel.setCharacterSize(11);
        addStopLabel.setFillColor(UITheme::ArcticWhite);
        addStopLabel.setString("+ Add Stopover Port");
        sf::FloatRect addStopBounds = addStopLabel.getLocalBounds();
        addStopLabel.setPosition(10 + (SIDEBAR_WIDTH - 20 - addStopBounds.width) / 2, sidebarY + 6);
        window.draw(addStopLabel);
        sidebarY += 36;

        stopRemoveHitboxes.clear();
        stopRemoveIndices.clear();
        LinkedListNode<string>* stopNode = itineraryStops.getHead();
        int stopIdx = 0;
        while (stopNode) {
            sf::RectangleShape stopRow(sf::Vector2f(SIDEBAR_WIDTH - 20, 26));
            stopRow.setPosition(10, sidebarY);
            bool rowHovered = (mousePos.x >= 10 && mousePos.x < SIDEBAR_WIDTH - 10 &&
                               mousePos.y >= sidebarY && mousePos.y < sidebarY + 26);
            stopRow.setFillColor(rowHovered ? sf::Color(35, 50, 75, 255) : UITheme::InputBackground);
            stopRow.setOutlineThickness(1);
            stopRow.setOutlineColor(UITheme::InputBorder);
            window.draw(stopRow);

            sf::Text stopText;
            stopText.setFont(font);
            stopText.setCharacterSize(10);
            stopText.setFillColor(UITheme::TextPrimary);
            stopText.setString(to_string(stopIdx + 1) + ". " + stopNode->data);
            stopText.setPosition(15, sidebarY + 6);
            window.draw(stopText);

            sf::RectangleShape removeBtn(sf::Vector2f(18, 18));
            removeBtn.setPosition(SIDEBAR_WIDTH - 35, sidebarY + 4);
            removeBtn.setFillColor(UITheme::WarningRed);
            window.draw(removeBtn);

            sf::Text removeText;
            removeText.setFont(font);
            removeText.setCharacterSize(12);
            removeText.setFillColor(UITheme::ArcticWhite);
            removeText.setString("×");
            removeText.setPosition(SIDEBAR_WIDTH - 31, sidebarY + 4);
            window.draw(removeText);

            stopRemoveHitboxes.push_back(removeBtn.getGlobalBounds());
            stopRemoveIndices.push_back(stopIdx);

            sidebarY += 30;
            stopNode = stopNode->next;
            stopIdx++;
        }

        // Stopover dropdown will be drawn at the end of sidebar (for proper z-order)
        stopDropdownY = addStopButtonY + 32;
        sidebarY += 15;
        
        // ========== PREFERENCES SECTION - REFACTORED ==========
        // Section header with line
        sf::RectangleShape prefDivider(sf::Vector2f(SIDEBAR_WIDTH - 20, 1));
        prefDivider.setPosition(10, sidebarY);
        prefDivider.setFillColor(sf::Color(0, 173, 181, 80));
        window.draw(prefDivider);
        sidebarY += 8;
        
        sectionTitle.setString("PREFERENCES");
        sectionTitle.setPosition(10, sidebarY);
        window.draw(sectionTitle);
        sidebarY += 28;
        
        // Algorithm Selection - Modern card style
        sf::RectangleShape algoCard(sf::Vector2f(SIDEBAR_WIDTH - 20, 50));
        algoCard.setPosition(10, sidebarY);
        algoCard.setFillColor(sf::Color(20, 35, 60, 200));
        algoCard.setOutlineThickness(1);
        algoCard.setOutlineColor(sf::Color(0, 173, 181, 100));
        window.draw(algoCard);
        
        // Lowest Cost option (left half)
        float halfWidth = (SIDEBAR_WIDTH - 24) / 2;
        bool costHovered = (mousePos.x >= 12 && mousePos.x < 12 + halfWidth &&
                           mousePos.y >= sidebarY + 2 && mousePos.y < sidebarY + 48);
        
        sf::RectangleShape costBtn(sf::Vector2f(halfWidth - 2, 46));
        costBtn.setPosition(12, sidebarY + 2);
        if (useDijkstra) {
            costBtn.setFillColor(sf::Color(0, 173, 181, 180));
        } else {
            costBtn.setFillColor(costHovered ? sf::Color(40, 55, 80) : sf::Color(25, 40, 65));
        }
        window.draw(costBtn);
        
        sf::Text costLabel;
        costLabel.setFont(font);
        costLabel.setCharacterSize(9);
        costLabel.setFillColor(useDijkstra ? UITheme::ArcticWhite : UITheme::TextSecondary);
        costLabel.setString("$ LOWEST\n    COST");
        costLabel.setPosition(22, sidebarY + 10);
        window.draw(costLabel);
        
        // Shortest Time option (right half)
        bool timeHovered = (mousePos.x >= 12 + halfWidth && mousePos.x < SIDEBAR_WIDTH - 12 &&
                           mousePos.y >= sidebarY + 2 && mousePos.y < sidebarY + 48);
        
        sf::RectangleShape timeBtn(sf::Vector2f(halfWidth - 2, 46));
        timeBtn.setPosition(12 + halfWidth + 2, sidebarY + 2);
        if (!useDijkstra) {
            timeBtn.setFillColor(sf::Color(0, 173, 181, 180));
        } else {
            timeBtn.setFillColor(timeHovered ? sf::Color(40, 55, 80) : sf::Color(25, 40, 65));
        }
        window.draw(timeBtn);
        
        sf::Text timeLabel;
        timeLabel.setFont(font);
        timeLabel.setCharacterSize(9);
        timeLabel.setFillColor(!useDijkstra ? UITheme::ArcticWhite : UITheme::TextSecondary);
        timeLabel.setString("SHORTEST\n    TIME");
        timeLabel.setPosition(22 + halfWidth + 10, sidebarY + 10);
        window.draw(timeLabel);
        
        sidebarY += 58;

        // Company filter dropdown - improved styling
        sf::Text companyLabel;
        companyLabel.setFont(font);
        companyLabel.setCharacterSize(9);
        companyLabel.setFillColor(UITheme::TextSecondary);
        companyLabel.setString("SHIPPING COMPANY");
        companyLabel.setPosition(10, sidebarY);
        window.draw(companyLabel);
        sidebarY += 16;

        sf::RectangleShape companyBox(sf::Vector2f(SIDEBAR_WIDTH - 20, 32));
        companyBoxY = sidebarY;
        bool companyHovered = (mousePos.x >= 10 && mousePos.x < SIDEBAR_WIDTH - 10 &&
                               mousePos.y >= sidebarY && mousePos.y < sidebarY + 32);
        companyBox.setPosition(10, sidebarY);
        companyBox.setFillColor(companyHovered ? sf::Color(35, 55, 85) : sf::Color(25, 40, 65));
        companyBox.setOutlineThickness(companyDropdownOpen ? 2 : 1);
        companyBox.setOutlineColor(companyDropdownOpen ? UITheme::MaritimeTeal : sf::Color(0, 173, 181, 100));
        window.draw(companyBox);

        sf::Text companyText;
        companyText.setFont(font);
        companyText.setCharacterSize(11);
        string companyDisplay = selectedCompanyIndex >= 0 ? companyFilter : "All Companies";
        companyText.setFillColor(selectedCompanyIndex >= 0 ? UITheme::MaritimeTeal : UITheme::TextPrimary);
        companyText.setString(companyDisplay);
        companyText.setPosition(15, sidebarY + 8);
        window.draw(companyText);

        arrow.setString(companyDropdownOpen ? "^" : "v");
        arrow.setCharacterSize(12);
        arrow.setFillColor(UITheme::MaritimeTeal);
        arrow.setPosition(SIDEBAR_WIDTH - 28, sidebarY + 8);
        window.draw(arrow);
        sidebarY += 40;
        companyDropdownY = sidebarY; // Store for click detection

        // Toggle buttons section - compact grid style
        sidebarY += 5;
        
        // Helper lambda to draw toggle switches
        auto drawToggle = [&](float y, const string& label, bool isOn, sf::Color onColor, float& outToggleY) -> bool {
            outToggleY = y;
            bool hovered = (mousePos.x >= 10 && mousePos.x < SIDEBAR_WIDTH - 10 &&
                           mousePos.y >= y && mousePos.y < y + 26);
            
            // Background
            sf::RectangleShape toggleBg(sf::Vector2f(SIDEBAR_WIDTH - 20, 26));
            toggleBg.setPosition(10, y);
            toggleBg.setFillColor(hovered ? sf::Color(30, 50, 75) : sf::Color(20, 35, 55));
            toggleBg.setOutlineThickness(1);
            toggleBg.setOutlineColor(isOn ? onColor : sf::Color(60, 80, 100));
            window.draw(toggleBg);
            
            // Toggle switch indicator
            sf::RectangleShape switchTrack(sf::Vector2f(32, 14));
            switchTrack.setPosition(SIDEBAR_WIDTH - 50, y + 6);
            switchTrack.setFillColor(isOn ? sf::Color(onColor.r, onColor.g, onColor.b, 150) : sf::Color(50, 60, 70));
            window.draw(switchTrack);
            
            sf::CircleShape switchKnob(6);
            switchKnob.setPosition(isOn ? SIDEBAR_WIDTH - 50 + 18 : SIDEBAR_WIDTH - 50 + 2, y + 7);
            switchKnob.setFillColor(isOn ? onColor : sf::Color(120, 130, 140));
            window.draw(switchKnob);
            
            // Label
            sf::Text toggleLabel;
            toggleLabel.setFont(font);
            toggleLabel.setCharacterSize(9);
            toggleLabel.setFillColor(isOn ? onColor : UITheme::TextSecondary);
            toggleLabel.setString(label);
            toggleLabel.setPosition(15, y + 6);
            window.draw(toggleLabel);
            
            return hovered;
        };
        
        // Draw all toggles
        float tempY;
        drawToggle(sidebarY, "Avoid Congested", avoidCongestedPorts, UITheme::WarningRed, tempY);
        avoidToggleY = tempY;
        sidebarY += 30;
        
        drawToggle(sidebarY, "Bidirectional [2]", useBidirectional, UITheme::SuccessGreen, tempY);
        bidirectionalToggleY = tempY;
        sidebarY += 30;
        
        string weatherLabel = "Weather Safe [W]";
        if (filterByWeather) weatherLabel += " (" + to_string(maxWeatherRisk) + ")";
        drawToggle(sidebarY, weatherLabel, filterByWeather, UITheme::CoralOrange, tempY);
        weatherToggleY = tempY;
        sidebarY += 30;
        
        drawToggle(sidebarY, "Cargo Check [G]", filterByCargo, UITheme::PortGold, tempY);
        cargoToggleY = tempY;
        sidebarY += 35;

        // Company dropdown overlay (draw last so it appears on top)
        if (companyDropdownOpen) {
            float dropY = companyBoxY + 32;
            int maxVisible = min(10, companyOptions.getSize() + 1);
            float dropHeight = maxVisible * 28 + 8;
            
            // Shadow
            sf::RectangleShape dropShadow(sf::Vector2f(SIDEBAR_WIDTH - 16, dropHeight + 4));
            dropShadow.setPosition(12, dropY + 2);
            dropShadow.setFillColor(sf::Color(0, 0, 0, 100));
            window.draw(dropShadow);
            
            // Dropdown background
            sf::RectangleShape dropdownBg(sf::Vector2f(SIDEBAR_WIDTH - 20, dropHeight));
            dropdownBg.setPosition(10, dropY);
            dropdownBg.setFillColor(sf::Color(15, 30, 50, 250));
            dropdownBg.setOutlineThickness(2);
            dropdownBg.setOutlineColor(UITheme::MaritimeTeal);
            window.draw(dropdownBg);
            
            // Header
            sf::RectangleShape dropHeader(sf::Vector2f(SIDEBAR_WIDTH - 22, 24));
            dropHeader.setPosition(11, dropY + 2);
            dropHeader.setFillColor(sf::Color(0, 173, 181, 50));
            window.draw(dropHeader);
            
            sf::Text headerText;
            headerText.setFont(font);
            headerText.setCharacterSize(9);
            headerText.setFillColor(UITheme::MaritimeTeal);
            headerText.setString("SELECT COMPANY");
            headerText.setPosition(15, dropY + 6);
            window.draw(headerText);

            for (int row = -1; row < companyOptions.getSize() && row < maxVisible - 1; row++) {
                float rowY = dropY + 28 + (row + 1) * 28;
                bool rowHovered = (mousePos.x >= 10 && mousePos.x < SIDEBAR_WIDTH - 10 &&
                                   mousePos.y >= rowY && mousePos.y < rowY + 26);
                bool isSelected = (row == -1 && selectedCompanyIndex < 0) || 
                                  (row >= 0 && companyOptions[row] == companyFilter);
                
                if (rowHovered || isSelected) {
                    sf::RectangleShape hoverRect(sf::Vector2f(SIDEBAR_WIDTH - 24, 26));
                    hoverRect.setPosition(12, rowY);
                    hoverRect.setFillColor(isSelected ? sf::Color(0, 173, 181, 100) : sf::Color(40, 60, 90));
                    window.draw(hoverRect);
                }

                sf::Text optionText;
                optionText.setFont(font);
                optionText.setCharacterSize(11);
                optionText.setFillColor(isSelected ? UITheme::MaritimeTeal : UITheme::TextPrimary);
                
                string optStr = row < 0 ? "All Companies" : companyOptions[row];
                optionText.setString(optStr);
                optionText.setPosition(18, rowY + 5);
                window.draw(optionText);
                
                // Checkmark for selected
                if (isSelected) {
                    sf::Text checkmark;
                    checkmark.setFont(font);
                    checkmark.setCharacterSize(12);
                    checkmark.setFillColor(UITheme::SuccessGreen);
                    checkmark.setString("*");
                    checkmark.setPosition(SIDEBAR_WIDTH - 30, rowY + 4);
                    window.draw(checkmark);
                }
            }
        }

        // Cargo toggle is now drawn by the lambda function above
        // sidebarY is already set after cargoToggleY
        
        // Feature 17: Ship Simulation Controls
        if (showSimulationControls && !computedPath.path.isEmpty()) {
            simControlsY = sidebarY;
            sf::Text simTitle;
            simTitle.setFont(font);
            simTitle.setCharacterSize(10);
            simTitle.setFillColor(UITheme::MaritimeTeal);
            simTitle.setString("SIMULATION [S/X]");
            simTitle.setPosition(10, simControlsY);
            window.draw(simTitle);
            sidebarY += 18;
            
            sf::Text simStatus;
            simStatus.setFont(font);
            simStatus.setCharacterSize(9);
            simStatus.setFillColor(shipSim.isActive ? UITheme::SuccessGreen : UITheme::TextSecondary);
            string statusStr = shipSim.isActive ? 
                (shipSim.isPaused ? "PAUSED" : shipSim.getStateName()) : "STOPPED";
            if (shipSim.isActive) {
                statusStr += " (Leg " + to_string(shipSim.currentLeg + 1) + "/" + 
                             to_string(shipSim.totalLegs) + ")";
                if (shipSim.state == ShipState::DOCKED) {
                    float remaining = shipSim.getRemainingLayoverTime();
                    statusStr += " [" + to_string((int)remaining) + "s]";
                }
            }
            simStatus.setString(statusStr);
            simStatus.setPosition(10, sidebarY);
            window.draw(simStatus);
            sidebarY += 20;
        }
        
        // ==================== DROPDOWN OVERLAYS (drawn last for proper z-order) ====================
        // Draw all dropdowns at the end so they appear on top of all other sidebar elements
        
        // Calculate dropdown positions (same as input box positions + 28)
        float calcOriginDropdownY = TOP_BAR_HEIGHT + 15 + 25 + 18 + 28;
        float calcDestDropdownY = calcOriginDropdownY + 38 + 18 + 28;
        
        // Origin dropdown overlay
        if (originDropdownOpen) {
            float dropdownY = calcOriginDropdownY;
            float maxHeight = HEIGHT - dropdownY - 50;
            int itemsToShow = (int)(maxHeight / 22);
            if (itemsToShow > allPorts.getSize()) itemsToShow = allPorts.getSize();
            if (itemsToShow > 15) itemsToShow = 15; // Limit dropdown size
            
            // Shadow
            sf::RectangleShape dropShadow(sf::Vector2f(SIDEBAR_WIDTH - 16, itemsToShow * 22 + 8));
            dropShadow.setPosition(12, dropdownY + 2);
            dropShadow.setFillColor(sf::Color(0, 0, 0, 120));
            window.draw(dropShadow);
            
            sf::RectangleShape dropdownBg(sf::Vector2f(SIDEBAR_WIDTH - 20, itemsToShow * 22 + 4));
            dropdownBg.setPosition(10, dropdownY);
            dropdownBg.setFillColor(sf::Color(15, 30, 50, 250));
            dropdownBg.setOutlineThickness(2);
            dropdownBg.setOutlineColor(UITheme::MaritimeTeal);
            window.draw(dropdownBg);
            
            for (int i = 0; i < itemsToShow && i < allPorts.getSize(); i++) {
                bool itemHovered = (mousePos.x >= 10 && mousePos.x < SIDEBAR_WIDTH - 10 &&
                                    mousePos.y >= dropdownY + i * 22 + 2 && mousePos.y < dropdownY + (i + 1) * 22 + 2);
                
                if (itemHovered) {
                    sf::RectangleShape hoverRect(sf::Vector2f(SIDEBAR_WIDTH - 22, 20));
                    hoverRect.setPosition(11, dropdownY + i * 22 + 2);
                    hoverRect.setFillColor(UITheme::ButtonDefault);
                    window.draw(hoverRect);
                }
                
                sf::Text portItem;
                portItem.setFont(font);
                portItem.setCharacterSize(10);
                portItem.setFillColor(UITheme::TextPrimary);
                portItem.setString(allPorts[i]);
                portItem.setPosition(15, dropdownY + i * 22 + 4);
                window.draw(portItem);
            }
        }
        
        // Destination dropdown overlay
        if (destDropdownOpen) {
            float dropdownY = calcDestDropdownY;
            float maxHeight = HEIGHT - dropdownY - 50;
            int itemsToShow = (int)(maxHeight / 22);
            if (itemsToShow > allPorts.getSize()) itemsToShow = allPorts.getSize();
            if (itemsToShow > 15) itemsToShow = 15; // Limit dropdown size
            
            // Shadow
            sf::RectangleShape dropShadow(sf::Vector2f(SIDEBAR_WIDTH - 16, itemsToShow * 22 + 8));
            dropShadow.setPosition(12, dropdownY + 2);
            dropShadow.setFillColor(sf::Color(0, 0, 0, 120));
            window.draw(dropShadow);
            
            sf::RectangleShape dropdownBg(sf::Vector2f(SIDEBAR_WIDTH - 20, itemsToShow * 22 + 4));
            dropdownBg.setPosition(10, dropdownY);
            dropdownBg.setFillColor(sf::Color(15, 30, 50, 250));
            dropdownBg.setOutlineThickness(2);
            dropdownBg.setOutlineColor(UITheme::MaritimeTeal);
            window.draw(dropdownBg);
            
            for (int i = 0; i < itemsToShow && i < allPorts.getSize(); i++) {
                bool itemHovered = (mousePos.x >= 10 && mousePos.x < SIDEBAR_WIDTH - 10 &&
                                    mousePos.y >= dropdownY + i * 22 + 2 && mousePos.y < dropdownY + (i + 1) * 22 + 2);
                
                if (itemHovered) {
                    sf::RectangleShape hoverRect(sf::Vector2f(SIDEBAR_WIDTH - 22, 20));
                    hoverRect.setPosition(11, dropdownY + i * 22 + 2);
                    hoverRect.setFillColor(UITheme::ButtonDefault);
                    window.draw(hoverRect);
                }
                
                sf::Text portItem;
                portItem.setFont(font);
                portItem.setCharacterSize(10);
                portItem.setFillColor(UITheme::TextPrimary);
                portItem.setString(allPorts[i]);
                portItem.setPosition(15, dropdownY + i * 22 + 4);
                window.draw(portItem);
            }
        }
        
        // Stopover dropdown overlay
        if (stopDropdownOpen && stopDropdownY > 0) {
            float dropdownY = stopDropdownY;
            float maxHeight = HEIGHT - dropdownY - 50;
            int itemsToShow = (int)(maxHeight / 22);
            if (itemsToShow > allPorts.getSize()) itemsToShow = allPorts.getSize();
            if (itemsToShow > 12) itemsToShow = 12; // Limit dropdown size
            
            // Shadow
            sf::RectangleShape dropShadow(sf::Vector2f(SIDEBAR_WIDTH - 16, itemsToShow * 22 + 8));
            dropShadow.setPosition(12, dropdownY + 2);
            dropShadow.setFillColor(sf::Color(0, 0, 0, 120));
            window.draw(dropShadow);
            
            sf::RectangleShape dropdownBg(sf::Vector2f(SIDEBAR_WIDTH - 20, itemsToShow * 22 + 4));
            dropdownBg.setPosition(10, dropdownY);
            dropdownBg.setFillColor(sf::Color(15, 30, 50, 250));
            dropdownBg.setOutlineThickness(2);
            dropdownBg.setOutlineColor(UITheme::MaritimeTeal);
            window.draw(dropdownBg);
            
            for (int i = 0; i < itemsToShow && i < allPorts.getSize(); i++) {
                bool itemHovered = (mousePos.x >= 10 && mousePos.x < SIDEBAR_WIDTH - 10 &&
                                    mousePos.y >= dropdownY + i * 22 + 2 && mousePos.y < dropdownY + (i + 1) * 22 + 2);
                
                if (itemHovered) {
                    sf::RectangleShape hoverRect(sf::Vector2f(SIDEBAR_WIDTH - 22, 20));
                    hoverRect.setPosition(11, dropdownY + i * 22 + 2);
                    hoverRect.setFillColor(UITheme::ButtonDefault);
                    window.draw(hoverRect);
                }
                
                sf::Text portItem;
                portItem.setFont(font);
                portItem.setCharacterSize(10);
                portItem.setFillColor(UITheme::TextPrimary);
                portItem.setString(allPorts[i]);
                portItem.setPosition(15, dropdownY + i * 22 + 4);
                window.draw(portItem);
            }
        }
        
        // ==================== DROPDOWN OVERLAY BACKGROUND ====================
        // Draw semi-transparent overlay when any dropdown is active
        if (activeDropdown != NONE) {
            sf::RectangleShape sidebarOverlay(sf::Vector2f(SIDEBAR_WIDTH, HEIGHT));
            sidebarOverlay.setPosition(0, 0);
            sidebarOverlay.setFillColor(sf::Color(0, 0, 0, 100));
            window.draw(sidebarOverlay);
        }
        
        // Date picker overlay (drawn last for proper z-order - above all other elements)
        if (datePickerOpen) {
            float pickerY = datePickerY;
            float pickerWidth = SIDEBAR_WIDTH - 20;
            float pickerHeight = 140 * SCALE;
            
            // Shadow for date picker popup
            sf::RectangleShape pickerShadow(sf::Vector2f(pickerWidth + 4, pickerHeight + 4));
            pickerShadow.setPosition(12, pickerY + 3);
            pickerShadow.setFillColor(sf::Color(0, 0, 0, 120));
            window.draw(pickerShadow);
            
            // Background panel
            sf::RectangleShape pickerBg(sf::Vector2f(pickerWidth, pickerHeight));
            pickerBg.setPosition(10, pickerY);
            pickerBg.setFillColor(sf::Color(15, 30, 55, 250));
            pickerBg.setOutlineThickness(2);
            pickerBg.setOutlineColor(UITheme::MaritimeTeal);
            window.draw(pickerBg);
            
            // Header
            sf::RectangleShape pickerHeader(sf::Vector2f(pickerWidth - 4, 22 * SCALE));
            pickerHeader.setPosition(12, pickerY + 2);
            pickerHeader.setFillColor(sf::Color(0, 173, 181, 60));
            window.draw(pickerHeader);
            
            sf::Text headerLabel;
            headerLabel.setFont(font);
            headerLabel.setCharacterSize(scaledFont(11, FONT_SCALE));
            headerLabel.setFillColor(UITheme::MaritimeTeal);
            headerLabel.setString("SELECT DATE (DD/MM/YYYY)");
            headerLabel.setPosition(15, pickerY + 5 * SCALE);
            window.draw(headerLabel);
            
            // ==================== EDITABLE DATE FIELDS ====================
            float fieldY = pickerY + 30 * SCALE;
            float fieldHeight = 32 * SCALE;
            float dayWidth = 45 * SCALE;
            float monthWidth = 45 * SCALE;
            float yearWidth = 65 * SCALE;
            float spacing = 8 * SCALE;
            float startX = 15;
            
            // Initialize input strings if empty
            if (dayInput.empty()) dayInput = to_string(selectedDate.day);
            if (monthInput.empty()) monthInput = to_string(selectedDate.month);
            if (yearInput.empty()) yearInput = to_string(selectedDate.year);
            
            // Day field
            bool dayHovered = (mousePos.x >= startX && mousePos.x < startX + dayWidth &&
                              mousePos.y >= fieldY && mousePos.y < fieldY + fieldHeight);
            sf::RectangleShape dayBox(sf::Vector2f(dayWidth, fieldHeight));
            dayBox.setPosition(startX, fieldY);
            dayBox.setFillColor(activeDateField == DATE_DAY ? sf::Color(40, 60, 90) : 
                               (dayHovered ? sf::Color(35, 50, 75) : UITheme::InputBackground));
            dayBox.setOutlineThickness(activeDateField == DATE_DAY ? 2 : 1);
            dayBox.setOutlineColor(activeDateField == DATE_DAY ? UITheme::MaritimeTeal : UITheme::InputBorder);
            window.draw(dayBox);
            
            sf::Text dayText;
            dayText.setFont(font);
            dayText.setCharacterSize(scaledFont(14, FONT_SCALE));
            dayText.setFillColor(UITheme::ArcticWhite);
            dayText.setString(dayInput + (activeDateField == DATE_DAY ? "_" : ""));
            sf::FloatRect dayBounds = dayText.getLocalBounds();
            dayText.setPosition(startX + (dayWidth - dayBounds.width) / 2, fieldY + 6 * SCALE);
            window.draw(dayText);
            
            sf::Text dayLabel;
            dayLabel.setFont(font);
            dayLabel.setCharacterSize(scaledFont(9, FONT_SCALE));
            dayLabel.setFillColor(UITheme::TextMuted);
            dayLabel.setString("Day");
            dayLabel.setPosition(startX + 12 * SCALE, fieldY - 14 * SCALE);
            window.draw(dayLabel);
            
            // Separator
            sf::Text sep1;
            sep1.setFont(font);
            sep1.setCharacterSize(scaledFont(16, FONT_SCALE));
            sep1.setFillColor(UITheme::TextSecondary);
            sep1.setString("/");
            sep1.setPosition(startX + dayWidth + spacing / 2, fieldY + 5 * SCALE);
            window.draw(sep1);
            
            // Month field
            float monthX = startX + dayWidth + spacing * 2;
            bool monthHovered = (mousePos.x >= monthX && mousePos.x < monthX + monthWidth &&
                                mousePos.y >= fieldY && mousePos.y < fieldY + fieldHeight);
            sf::RectangleShape monthBox(sf::Vector2f(monthWidth, fieldHeight));
            monthBox.setPosition(monthX, fieldY);
            monthBox.setFillColor(activeDateField == DATE_MONTH ? sf::Color(40, 60, 90) : 
                                 (monthHovered ? sf::Color(35, 50, 75) : UITheme::InputBackground));
            monthBox.setOutlineThickness(activeDateField == DATE_MONTH ? 2 : 1);
            monthBox.setOutlineColor(activeDateField == DATE_MONTH ? UITheme::MaritimeTeal : UITheme::InputBorder);
            window.draw(monthBox);
            
            sf::Text monthText;
            monthText.setFont(font);
            monthText.setCharacterSize(scaledFont(14, FONT_SCALE));
            monthText.setFillColor(UITheme::ArcticWhite);
            monthText.setString(monthInput + (activeDateField == DATE_MONTH ? "_" : ""));
            sf::FloatRect monthBounds = monthText.getLocalBounds();
            monthText.setPosition(monthX + (monthWidth - monthBounds.width) / 2, fieldY + 6 * SCALE);
            window.draw(monthText);
            
            sf::Text monthLabel;
            monthLabel.setFont(font);
            monthLabel.setCharacterSize(scaledFont(9, FONT_SCALE));
            monthLabel.setFillColor(UITheme::TextMuted);
            monthLabel.setString("Month");
            monthLabel.setPosition(monthX + 8 * SCALE, fieldY - 14 * SCALE);
            window.draw(monthLabel);
            
            // Separator
            sf::Text sep2;
            sep2.setFont(font);
            sep2.setCharacterSize(scaledFont(16, FONT_SCALE));
            sep2.setFillColor(UITheme::TextSecondary);
            sep2.setString("/");
            sep2.setPosition(monthX + monthWidth + spacing / 2, fieldY + 5 * SCALE);
            window.draw(sep2);
            
            // Year field
            float yearX = monthX + monthWidth + spacing * 2;
            bool yearHovered = (mousePos.x >= yearX && mousePos.x < yearX + yearWidth &&
                               mousePos.y >= fieldY && mousePos.y < fieldY + fieldHeight);
            sf::RectangleShape yearBox(sf::Vector2f(yearWidth, fieldHeight));
            yearBox.setPosition(yearX, fieldY);
            yearBox.setFillColor(activeDateField == DATE_YEAR ? sf::Color(40, 60, 90) : 
                                (yearHovered ? sf::Color(35, 50, 75) : UITheme::InputBackground));
            yearBox.setOutlineThickness(activeDateField == DATE_YEAR ? 2 : 1);
            yearBox.setOutlineColor(activeDateField == DATE_YEAR ? UITheme::MaritimeTeal : UITheme::InputBorder);
            window.draw(yearBox);
            
            sf::Text yearText;
            yearText.setFont(font);
            yearText.setCharacterSize(scaledFont(14, FONT_SCALE));
            yearText.setFillColor(UITheme::ArcticWhite);
            yearText.setString(yearInput + (activeDateField == DATE_YEAR ? "_" : ""));
            sf::FloatRect yearBounds = yearText.getLocalBounds();
            yearText.setPosition(yearX + (yearWidth - yearBounds.width) / 2, fieldY + 6 * SCALE);
            window.draw(yearText);
            
            sf::Text yearLabel;
            yearLabel.setFont(font);
            yearLabel.setCharacterSize(scaledFont(9, FONT_SCALE));
            yearLabel.setFillColor(UITheme::TextMuted);
            yearLabel.setString("Year");
            yearLabel.setPosition(yearX + 18 * SCALE, fieldY - 14 * SCALE);
            window.draw(yearLabel);
            
            // ==================== QUICK NAV BUTTONS ====================
            float navY = pickerY + 75 * SCALE;
            float btnWidth = 35 * SCALE;
            float btnHeight = 26 * SCALE;
            
            // Check if at date limits
            bool atMinDate = (selectedDate <= MIN_ROUTE_DATE);
            bool atMaxDate = (selectedDate >= MAX_ROUTE_DATE);
            
            // Previous day button
            bool prevHovered = (mousePos.x >= 15 && mousePos.x < 15 + btnWidth &&
                               mousePos.y >= navY && mousePos.y < navY + btnHeight);
            sf::RectangleShape prevBtn(sf::Vector2f(btnWidth, btnHeight));
            prevBtn.setPosition(15, navY);
            prevBtn.setFillColor(atMinDate ? sf::Color(50, 50, 50, 150) : 
                                (prevHovered ? UITheme::ButtonHover : UITheme::ButtonDefault));
            prevBtn.setOutlineThickness(1);
            prevBtn.setOutlineColor(atMinDate ? sf::Color(70, 70, 70) : UITheme::MaritimeTeal);
            window.draw(prevBtn);
            
            sf::Text prevText;
            prevText.setFont(font);
            prevText.setString("<");
            prevText.setCharacterSize(scaledFont(16, FONT_SCALE));
            prevText.setFillColor(atMinDate ? sf::Color(90, 90, 90) : UITheme::ArcticWhite);
            prevText.setPosition(15 + btnWidth / 2 - 5, navY + 3 * SCALE);
            window.draw(prevText);
            
            // Next day button  
            bool nextHovered = (mousePos.x >= SIDEBAR_WIDTH - 15 - btnWidth && mousePos.x < SIDEBAR_WIDTH - 15 &&
                               mousePos.y >= navY && mousePos.y < navY + btnHeight);
            sf::RectangleShape nextBtn(sf::Vector2f(btnWidth, btnHeight));
            nextBtn.setPosition(SIDEBAR_WIDTH - 15 - btnWidth, navY);
            nextBtn.setFillColor(atMaxDate ? sf::Color(50, 50, 50, 150) : 
                                (nextHovered ? UITheme::ButtonHover : UITheme::ButtonDefault));
            nextBtn.setOutlineThickness(1);
            nextBtn.setOutlineColor(atMaxDate ? sf::Color(70, 70, 70) : UITheme::MaritimeTeal);
            window.draw(nextBtn);
            
            sf::Text nextText;
            nextText.setFont(font);
            nextText.setString(">");
            nextText.setCharacterSize(scaledFont(16, FONT_SCALE));
            nextText.setFillColor(atMaxDate ? sf::Color(90, 90, 90) : UITheme::ArcticWhite);
            nextText.setPosition(SIDEBAR_WIDTH - 15 - btnWidth / 2 - 5, navY + 3 * SCALE);
            window.draw(nextText);
            
            // Today button (center)
            float todayBtnWidth = 60 * SCALE;
            float todayX = 15 + (SIDEBAR_WIDTH - 30 - todayBtnWidth) / 2;
            bool todayHovered = (mousePos.x >= todayX && mousePos.x < todayX + todayBtnWidth &&
                                mousePos.y >= navY && mousePos.y < navY + btnHeight);
            sf::RectangleShape todayBtn(sf::Vector2f(todayBtnWidth, btnHeight));
            todayBtn.setPosition(todayX, navY);
            todayBtn.setFillColor(todayHovered ? UITheme::ButtonHover : sf::Color(0, 100, 90, 200));
            todayBtn.setOutlineThickness(1);
            todayBtn.setOutlineColor(UITheme::MaritimeTeal);
            window.draw(todayBtn);
            
            sf::Text todayText;
            todayText.setFont(font);
            todayText.setString("Today");
            todayText.setCharacterSize(scaledFont(11, FONT_SCALE));
            todayText.setFillColor(UITheme::ArcticWhite);
            sf::FloatRect todayBounds = todayText.getLocalBounds();
            todayText.setPosition(todayX + (todayBtnWidth - todayBounds.width) / 2, navY + 5 * SCALE);
            window.draw(todayText);
            
            // Available date range info
            sf::Text rangeText;
            rangeText.setFont(font);
            rangeText.setCharacterSize(scaledFont(9, FONT_SCALE));
            rangeText.setFillColor(UITheme::TextMuted);
            rangeText.setString("Range: " + MIN_ROUTE_DATE.toString() + " - " + MAX_ROUTE_DATE.toString());
            sf::FloatRect rangeBounds = rangeText.getLocalBounds();
            rangeText.setPosition(10 + (pickerWidth - rangeBounds.width) / 2, pickerY + 108 * SCALE);
            window.draw(rangeText);
            
            // Keyboard hint
            sf::Text hintText;
            hintText.setFont(font);
            hintText.setCharacterSize(scaledFont(8, FONT_SCALE));
            hintText.setFillColor(UITheme::TextMuted);
            hintText.setString("Click field to edit | Tab to switch | Enter to confirm");
            sf::FloatRect hintBounds = hintText.getLocalBounds();
            hintText.setPosition(10 + (pickerWidth - hintBounds.width) / 2, pickerY + 122 * SCALE);
            window.draw(hintText);
        }
        
        // ==================== CENTER CANVAS (MAP) ====================
        // Set canvas view
        canvasView.setCenter(CANVAS_WIDTH / 2 + mapOffset.x, CANVAS_HEIGHT / 2 + mapOffset.y);
        window.setView(canvasView);
        
        // Draw background map if available
        if (hasMapBackground) {
            window.draw(mapSprite);
        } else {
            // Draw ocean background
            sf::RectangleShape oceanBg(sf::Vector2f(CANVAS_WIDTH * 2, CANVAS_HEIGHT * 2));
            oceanBg.setPosition(-CANVAS_WIDTH, -CANVAS_HEIGHT);
            oceanBg.setFillColor(sf::Color(10, 25, 47));
            window.draw(oceanBg);
        }

        // Draw all edges (use filtered graph if subgraph is active) - Enhanced visualization
        Graph* graphToRender = useSubgraph ? &filteredGraph : &graph;
        DynamicArray<string> portsToRender = graphToRender->getAllPorts();
        
        // Reset edge hover state
        showEdgeHover = false;
        
        // Get canvas mouse position for edge hover detection
        sf::Vector2f canvasMousePos(0, 0);
        bool mouseInCanvas = (mousePos.x >= SIDEBAR_WIDTH && mousePos.x < WIDTH - RIGHT_PANEL_WIDTH &&
                             mousePos.y >= TOP_BAR_HEIGHT && mousePos.y < HEIGHT - BOTTOM_BAR_HEIGHT);
        if (mouseInCanvas) {
            canvasMousePos = window.mapPixelToCoords(sf::Vector2i((int)mousePos.x, (int)mousePos.y), canvasView);
        }

        for (int i = 0; i < portsToRender.getSize(); i++) {
            if (!graphToRender->hasVertex(portsToRender[i])) continue;
            Vertex& vertex = graphToRender->getVertex(portsToRender[i]);
            for (int e = 0; e < vertex.edges.getSize(); e++) {
                Edge& edge = vertex.edges[e];
                if (graphToRender->hasVertex(edge.dest)) {
                    // Skip drawing reverse edges to reduce clutter (only draw A->B, not B->A)
                    if (portsToRender[i] > edge.dest) continue;
                    
                    sf::Vector2f pos1 = vertex.pos;
                    sf::Vector2f pos2 = graphToRender->getVertex(edge.dest).pos;

                    // ==================== VISUAL FILTERING SYSTEM ====================
                    // Determine if this edge should be highlighted, faded, or normal
                    bool isCompanyHighlighted = false;
                    bool isWeatherFiltered = false;
                    bool isAvoidedEdge = false;
                    
                    // Check company filter - highlight matching company routes
                    if (!companyFilter.empty()) {
                        isCompanyHighlighted = (edge.company == companyFilter);
                    }
                    
                    // Check weather filter - fade dangerous routes
                    if (filterByWeather && edge.weatherRisk > maxWeatherRisk) {
                        isWeatherFiltered = true;
                    }
                    
                    // Check avoided ports
                    if (routePrefs.filterByPorts) {
                        for (int ap = 0; ap < routePrefs.avoidPorts.getSize(); ap++) {
                            if (portsToRender[i] == routePrefs.avoidPorts[ap] || 
                                edge.dest == routePrefs.avoidPorts[ap]) {
                                isAvoidedEdge = true;
                                break;
                            }
                        }
                    }
                    
                    // Weather-based edge colors with filtering support
                    sf::Color edgeColor;
                    int baseAlpha = useSubgraph ? 80 : 50;
                    int alpha = baseAlpha;
                    
                    // Apply filtering effects
                    if (isCompanyHighlighted) {
                        // HIGHLIGHT: Company routes get bright gold color and higher alpha
                        alpha = 200;
                        edgeColor = sf::Color(255, 200, 50, alpha);  // Bright gold
                    } else if (!companyFilter.empty()) {
                        // FADE: Non-company routes when company filter is active
                        alpha = 25;
                        edgeColor = sf::Color(80, 80, 80, alpha);  // Very faded gray
                    } else if (isWeatherFiltered) {
                        // FADE: Weather-filtered routes (still visible but faded)
                        alpha = 30;
                        edgeColor = sf::Color(100, 50, 50, alpha);  // Faded red tint
                    } else {
                        // Normal weather-based coloring
                        switch(edge.weatherRisk) {
                            case 0: edgeColor = sf::Color(0, 173, 181, alpha); break;     // Calm - Teal
                            case 1: edgeColor = sf::Color(100, 200, 180, alpha); break;   // Light - Light teal
                            case 2: edgeColor = sf::Color(255, 183, 3, alpha); break;     // Moderate - Gold
                            case 3: edgeColor = sf::Color(255, 140, 0, alpha); break;     // Rough - Orange
                            case 4: edgeColor = sf::Color(255, 80, 80, alpha + 30); break;// Storm warning - Red
                            case 5: edgeColor = sf::Color(180, 0, 0, alpha + 50); break;  // Severe storm - Dark red
                            default: edgeColor = sf::Color(0, 173, 181, alpha);
                        }
                    }

                    // Draw avoided port edges with dashed pattern
                    if (isAvoidedEdge) {
                        alpha = min(alpha / 3, 25);
                        edgeColor = sf::Color(100, 50, 50, alpha);  // Faded red
                        sf::Vector2f dir = pos2 - pos1;
                        float len = sqrt(dir.x * dir.x + dir.y * dir.y);
                        int segments = (int)(len / 20);
                        if (segments < 2) segments = 2;
                        for (int seg = 0; seg < segments; seg += 2) {
                            float t1 = seg / (float)segments;
                            float t2 = min((seg + 1) / (float)segments, 1.0f);
                            sf::Vertex dashLine[] = {
                                sf::Vertex(pos1 + dir * t1, edgeColor),
                                sf::Vertex(pos1 + dir * t2, edgeColor)
                            };
                            window.draw(dashLine, 2, sf::Lines);
                        }
                        continue; // Skip normal drawing
                    }
                    
                    // Draw weather-filtered edges with dashed pattern (but still visible)
                    if (isWeatherFiltered && !isCompanyHighlighted) {
                        sf::Vector2f dir = pos2 - pos1;
                        float len = sqrt(dir.x * dir.x + dir.y * dir.y);
                        int segments = (int)(len / 15);
                        if (segments < 2) segments = 2;
                        for (int seg = 0; seg < segments; seg += 2) {
                            float t1 = seg / (float)segments;
                            float t2 = min((seg + 1) / (float)segments, 1.0f);
                            sf::Vertex dashLine[] = {
                                sf::Vertex(pos1 + dir * t1, edgeColor),
                                sf::Vertex(pos1 + dir * t2, edgeColor)
                            };
                            window.draw(dashLine, 2, sf::Lines);
                        }
                        
                        // Draw warning icon for filtered weather routes
                        sf::Vector2f midPoint = (pos1 + pos2) * 0.5f;
                        sf::CircleShape warningIcon(4 * SCALE);
                        warningIcon.setOrigin(4 * SCALE, 4 * SCALE);
                        warningIcon.setPosition(midPoint);
                        warningIcon.setFillColor(sf::Color(180, 50, 50, 80));
                        warningIcon.setOutlineThickness(1);
                        warningIcon.setOutlineColor(sf::Color(255, 100, 100, 100));
                        window.draw(warningIcon);
                        continue;
                    }
                    
                    // Draw company-highlighted edges with thicker line
                    if (isCompanyHighlighted) {
                        // Draw a glow effect behind the edge
                        for (int g = 3; g >= 1; g--) {
                            sf::Color glowColor(255, 200, 50, 30 + g * 10);
                            sf::Vertex glowLine[] = {
                                sf::Vertex(pos1, glowColor),
                                sf::Vertex(pos2, glowColor)
                            };
                            window.draw(glowLine, 2, sf::Lines);
                        }
                    }
                    
                    // Check if mouse is hovering near this edge (for tooltip)
                    if (mouseInCanvas && !showEdgeHover) {
                        // Calculate distance from mouse to line segment
                        sf::Vector2f lineVec = pos2 - pos1;
                        sf::Vector2f mouseVec = canvasMousePos - pos1;
                        float lineLen = sqrt(lineVec.x * lineVec.x + lineVec.y * lineVec.y);
                        if (lineLen > 1.0f) {
                            float t = (mouseVec.x * lineVec.x + mouseVec.y * lineVec.y) / (lineLen * lineLen);
                            t = max(0.0f, min(1.0f, t));
                            sf::Vector2f closest = pos1 + lineVec * t;
                            float dist = sqrt((canvasMousePos.x - closest.x) * (canvasMousePos.x - closest.x) +
                                            (canvasMousePos.y - closest.y) * (canvasMousePos.y - closest.y));
                            
                            if (dist < 15.0f) {
                                showEdgeHover = true;
                                hoveredEdgeFrom = portsToRender[i];
                                hoveredEdgeTo = edge.dest;
                                hoveredEdgeData = edge;
                                edgeHoverPos = closest;
                                
                                // Highlight hovered edge
                                edgeColor.a = 255;
                            }
                        }
                    }

                    sf::Vertex line[] = {
                        sf::Vertex(pos1, edgeColor),
                        sf::Vertex(pos2, edgeColor)
                    };
                    window.draw(line, 2, sf::Lines);
                    
                    // Draw storm indicator for high-risk routes
                    if (edge.weatherRisk >= 4) {
                        sf::Vector2f midPoint = (pos1 + pos2) * 0.5f;
                        sf::CircleShape stormIcon(5);
                        stormIcon.setPosition(midPoint.x - 5, midPoint.y - 5);
                        stormIcon.setFillColor(sf::Color(255, 50, 50, 200));
                        stormIcon.setOutlineThickness(1);
                        stormIcon.setOutlineColor(sf::Color::White);
                        window.draw(stormIcon);
                    }
                }
            }
        }

        // Draw avoided ports with visual filtering
        if (routePrefs.filterByPorts && routePrefs.avoidPorts.getSize() > 0) {
            for (int i = 0; i < routePrefs.avoidPorts.getSize(); i++) {
                string avoidedPort = routePrefs.avoidPorts[i];
                if (graphToRender->hasVertex(avoidedPort)) {
                    sf::Vector2f pos = graphToRender->getVertex(avoidedPort).pos;
                    drawFilteredPort(window, pos, 12.0f, "Congested", font);
                }
            }
        }
        
        // Draw faded ports not in subgraph
        if (useSubgraph) {
            for (int i = 0; i < allPorts.getSize(); i++) {
                if (filteredGraph.hasVertex(allPorts[i])) continue;

                sf::Vector2f pos = graph.getVertex(allPorts[i]).pos;
                sf::CircleShape port(6);
                port.setPosition(pos.x - 6, pos.y - 6);
                port.setFillColor(sf::Color(50, 50, 50, 100));
                port.setOutlineThickness(1);
                port.setOutlineColor(sf::Color(100, 100, 100, 100));
                window.draw(port);
            }
        }

        // Draw visited nodes during algorithm visualization - Enhanced with pulsing effect
        float pulseTime = animationClock.getElapsedTime().asSeconds();
        for (int i = 0; i < animationStep && i < visitedNodes.getSize(); i++) {
            Graph* checkGraph = graph.hasVertex(visitedNodes[i]) ? &graph : &filteredGraph;
            if (checkGraph->hasVertex(visitedNodes[i])) {
                sf::Vector2f pos = checkGraph->getVertex(visitedNodes[i]).pos;
                
                // Calculate pulsing radius for the most recently visited node
                float baseRadius = 14.0f;
                float radius = baseRadius;
                if (i == animationStep - 1) {
                    // Pulsing effect for the current node being explored
                    float pulse = sin(pulseTime * 6.0f) * 0.3f + 1.0f;
                    radius = baseRadius * pulse;
                }
                
                sf::CircleShape visitedNode(radius);
                visitedNode.setPosition(pos.x - radius, pos.y - radius);
                
                // Color coding: older nodes fade, recent ones are brighter
                int age = animationStep - i - 1;
                int alpha = 255 - min(age * 15, 180); // Fade older nodes
                
                sf::Color visitColor = sf::Color(255, 183, 3, alpha);
                if (advancedVisualizationMode) {
                    // Bidirectional search visualization: forward=green, backward=red
                    visitColor = (i % 2 == 0) ? UITheme::SuccessGreen : UITheme::WarningRed;
                    visitColor.a = alpha;
                }
                
                visitedNode.setFillColor(visitColor);
                visitedNode.setOutlineThickness(i == animationStep - 1 ? 3 : 2);
                visitedNode.setOutlineColor(i == animationStep - 1 ? UITheme::ArcticWhite : UITheme::PortGold);
                window.draw(visitedNode);
                
                // Draw order number for recent nodes
                if (age < 5 && advancedVisualizationMode) {
                    sf::Text orderText;
                    orderText.setFont(font);
                    orderText.setCharacterSize(8);
                    orderText.setFillColor(UITheme::DeepOceanBlue);
                    orderText.setString(to_string(i + 1));
                    sf::FloatRect textBounds = orderText.getLocalBounds();
                    orderText.setPosition(pos.x - textBounds.width / 2, pos.y - textBounds.height / 2 - 3);
                    window.draw(orderText);
                }
            }
        }

        // Draw computed path - Enhanced with gradient effect
        if (!computedPath.path.isEmpty()) {
            LinkedListNode<string>* pathNode = computedPath.path.getHead();
            LinkedListNode<Edge>* edgeNode = computedPath.edges.getHead();

            while (pathNode && pathNode->next && edgeNode) {
                string from = pathNode->data;
                string to = pathNode->next->data;

                // Safety check: ensure both ports exist before accessing
                // Check both graphs (main graph and filtered graph)
                Graph* pathGraph = graph.hasVertex(from) ? &graph : &filteredGraph;
                if (!pathGraph->hasVertex(from)) pathGraph = &filteredGraph;
                if (!pathGraph->hasVertex(from)) pathGraph = &graph;
                
                if (pathGraph->hasVertex(from) && pathGraph->hasVertex(to)) {
                    const Vertex& v1 = pathGraph->getVertex(from);
                    const Vertex& v2 = pathGraph->getVertex(to);
                    sf::Vector2f pos1 = v1.pos;
                    sf::Vector2f pos2 = v2.pos;
                    
                    // Skip if positions are invalid (0,0 and not initialized)
                    if ((pos1.x == 0 && pos1.y == 0) || (pos2.x == 0 && pos2.y == 0)) {
                        pathNode = pathNode->next;
                        edgeNode = edgeNode->next;
                        continue;
                    }

                    // Draw thick highlighted optimal path
                    sf::Vertex line[] = {
                        sf::Vertex(pos1, UITheme::SuccessGreen),
                        sf::Vertex(pos2, UITheme::PortGold)
                    };
                    // Draw multiple times for thickness effect
                    for (int t = 0; t < 3; t++) {
                        window.draw(line, 2, sf::Lines);
                    }
                    
                    // Draw direction arrow at midpoint (Feature: sequential arrow chain)
                    sf::Vector2f midPoint = (pos1 + pos2) * 0.5f;
                    sf::Vector2f dir = pos2 - pos1;
                    float len = sqrt(dir.x * dir.x + dir.y * dir.y);
                    if (len > 1.0f) {
                        dir.x /= len;
                        dir.y /= len;
                        
                        // Create arrow triangle
                        sf::ConvexShape arrow;
                        arrow.setPointCount(3);
                        float arrowSize = 10.0f;
                        
                        // Arrow pointing in direction of travel
                        sf::Vector2f perpDir(-dir.y, dir.x);
                        arrow.setPoint(0, midPoint + dir * arrowSize);
                        arrow.setPoint(1, midPoint - dir * (arrowSize * 0.5f) + perpDir * (arrowSize * 0.5f));
                        arrow.setPoint(2, midPoint - dir * (arrowSize * 0.5f) - perpDir * (arrowSize * 0.5f));
                        
                        arrow.setFillColor(UITheme::CoralOrange);
                        arrow.setOutlineThickness(1);
                        arrow.setOutlineColor(UITheme::ArcticWhite);
                        window.draw(arrow);
                    }

                    // Draw edge info tooltip
                    sf::Text edgeText;
                    edgeText.setFont(font);
                    edgeText.setCharacterSize(10);
                    edgeText.setFillColor(UITheme::ArcticWhite);
                    edgeText.setString(edgeNode->data.company + "\n$" +
                        to_string((int)edgeNode->data.cost));
                    edgeText.setPosition(midPoint.x + 15, midPoint.y - 10);
                    window.draw(edgeText);
                }

                pathNode = pathNode->next;
                edgeNode = edgeNode->next;
            }
        }

        // Draw all ports - Enhanced visualization with filtering support
        for (int i = 0; i < portsToRender.getSize(); i++) {
            if (!graphToRender->hasVertex(portsToRender[i])) continue;
            Vertex& renderVertex = graphToRender->getVertex(portsToRender[i]);
            sf::Vector2f pos = renderVertex.pos;
            
            // ==================== PORT FILTERING LOGIC ====================
            // Check if port has routes for selected company
            bool hasCompanyRoutes = false;
            bool hasWeatherSafeRoutes = false;
            bool isAvoidedPort = false;
            
            // Check company filter
            if (!companyFilter.empty()) {
                for (int e = 0; e < renderVertex.edges.getSize(); e++) {
                    if (renderVertex.edges[e].company == companyFilter) {
                        hasCompanyRoutes = true;
                        break;
                    }
                }
            } else {
                hasCompanyRoutes = true;  // No filter = all ports have routes
            }
            
            // Check weather filter
            if (filterByWeather) {
                for (int e = 0; e < renderVertex.edges.getSize(); e++) {
                    if (renderVertex.edges[e].weatherRisk <= maxWeatherRisk) {
                        hasWeatherSafeRoutes = true;
                        break;
                    }
                }
            } else {
                hasWeatherSafeRoutes = true;  // No filter = all routes safe
            }
            
            // Check if this is an avoided port
            for (int ap = 0; ap < routePrefs.avoidPorts.getSize(); ap++) {
                if (portsToRender[i] == routePrefs.avoidPorts[ap]) {
                    isAvoidedPort = true;
                    break;
                }
            }
            
            // Determine if port should be faded
            bool isPortFaded = (!hasCompanyRoutes || !hasWeatherSafeRoutes) && 
                               portsToRender[i] != selectedOrigin && 
                               portsToRender[i] != selectedDestination;
            
            // Determine port size
            float portRadius = 10.0f * SCALE;
            if (portsToRender[i] == selectedOrigin || portsToRender[i] == selectedDestination) {
                portRadius = 14.0f * SCALE;
            } else if (hasCompanyRoutes && !companyFilter.empty()) {
                portRadius = 12.0f * SCALE;  // Slightly larger for company ports
            }
            
            sf::CircleShape port(portRadius);
            port.setPosition(pos.x - portRadius, pos.y - portRadius);

            // Enhanced color scheme based on selection AND filtering
            if (portsToRender[i] == selectedOrigin) {
                port.setFillColor(UITheme::SuccessGreen);
                port.setOutlineThickness(3);
                port.setOutlineColor(UITheme::SuccessGreen);
            }
            else if (portsToRender[i] == selectedDestination) {
                port.setFillColor(UITheme::WarningRed);
                port.setOutlineThickness(3);
                port.setOutlineColor(UITheme::WarningRed);
            }
            else if (isAvoidedPort) {
                // Avoided port: faded red with X marker
                port.setFillColor(sf::Color(80, 40, 40, 120));
                port.setOutlineThickness(2);
                port.setOutlineColor(sf::Color(180, 80, 80, 150));
            }
            else if (isPortFaded) {
                // Faded port: very dim
                port.setFillColor(sf::Color(60, 60, 70, 80));
                port.setOutlineThickness(1);
                port.setOutlineColor(sf::Color(100, 100, 110, 100));
            }
            else if (hasCompanyRoutes && !companyFilter.empty()) {
                // Company port: highlighted in gold
                port.setFillColor(sf::Color(255, 200, 50, 220));
                port.setOutlineThickness(3);
                port.setOutlineColor(sf::Color(255, 220, 100));
            }
            else {
                port.setFillColor(UITheme::MaritimeTeal);
                port.setOutlineThickness(2);
                port.setOutlineColor(UITheme::ArcticWhite);
            }
            window.draw(port);
            
            // Draw X marker for avoided ports
            if (isAvoidedPort) {
                float xSize = 6 * SCALE;
                sf::RectangleShape xLine1(sf::Vector2f(xSize * 2, 2 * SCALE));
                xLine1.setOrigin(xSize, 1 * SCALE);
                xLine1.setPosition(pos);
                xLine1.setRotation(45);
                xLine1.setFillColor(sf::Color(255, 100, 100, 200));
                window.draw(xLine1);
                
                sf::RectangleShape xLine2(sf::Vector2f(xSize * 2, 2 * SCALE));
                xLine2.setOrigin(xSize, 1 * SCALE);
                xLine2.setPosition(pos);
                xLine2.setRotation(-45);
                xLine2.setFillColor(sf::Color(255, 100, 100, 200));
                window.draw(xLine2);
            }
            
            // Draw company marker for filtered ports
            if (hasCompanyRoutes && !companyFilter.empty() && !isPortFaded) {
                sf::CircleShape companyDot(4 * SCALE);
                companyDot.setOrigin(4 * SCALE, 4 * SCALE);
                companyDot.setPosition(pos.x + portRadius - 2 * SCALE, pos.y - portRadius + 2 * SCALE);
                companyDot.setFillColor(sf::Color(255, 220, 100));
                companyDot.setOutlineThickness(1);
                companyDot.setOutlineColor(sf::Color(200, 150, 50));
                window.draw(companyDot);
            }

            int queueSize = renderVertex.dockQueue.size();
            if (queueSize > 0) {
                sf::CircleShape queueMarker(6);
                queueMarker.setPosition(pos.x + portRadius - 3, pos.y - portRadius - 10);
                queueMarker.setFillColor(UITheme::WarningRed);
                window.draw(queueMarker);

                sf::Text queueText;
                queueText.setFont(font);
                queueText.setCharacterSize(9);
                queueText.setFillColor(UITheme::ArcticWhite);
                queueText.setString(to_string(queueSize));
                queueText.setPosition(pos.x + portRadius - 2, pos.y - portRadius - 12);
                window.draw(queueText);
            }

            // Draw port name with better styling - show on hover or when zoomed in
            bool portHovered = false;
            if (mousePos.x >= SIDEBAR_WIDTH && mousePos.x < WIDTH - RIGHT_PANEL_WIDTH &&
                mousePos.y >= TOP_BAR_HEIGHT && mousePos.y < HEIGHT - BOTTOM_BAR_HEIGHT) {
                sf::Vector2f canvasMousePos = window.mapPixelToCoords(sf::Vector2i((int)mousePos.x, (int)mousePos.y), canvasView);
                float dx = canvasMousePos.x - pos.x;
                float dy = canvasMousePos.y - pos.y;
                float dist = sqrt(dx * dx + dy * dy);
                if (dist < 25) {
                    portHovered = true;
                    hoveredPort = portsToRender[i];
                    // Highlight port on hover
                    sf::CircleShape hoverCircle(portRadius + 3);
                    hoverCircle.setPosition(pos.x - portRadius - 3, pos.y - portRadius - 3);
                    hoverCircle.setFillColor(sf::Color::Transparent);
                    hoverCircle.setOutlineThickness(2);
                    hoverCircle.setOutlineColor(UITheme::PortGold);
                    window.draw(hoverCircle);
                }
            }
            
            // Always show port names
            sf::Text portName;
            portName.setFont(font);
            portName.setString(portsToRender[i]);
            portName.setCharacterSize(scaledFont(portHovered ? 13 : 12, FONT_SCALE));
            portName.setFillColor(portHovered ? UITheme::PortGold : UITheme::ArcticWhite);
            sf::FloatRect nameBounds = portName.getLocalBounds();
            portName.setPosition(pos.x + portRadius + 5 * SCALE, pos.y - nameBounds.height / 2);
            window.draw(portName);
            
            // Check if this port is in the docking timeline (part of computed route)
            bool hasLayoverData = false;
            DockingEvent portDockingEvent;
            for (int d = 0; d < dockingTimeline.getSize(); d++) {
                if (dockingTimeline[d].port == portsToRender[i]) {
                    hasLayoverData = true;
                    portDockingEvent = dockingTimeline[d];
                    break;
                }
            }
            
            // Draw layover clock icon for ports in the route
            if (hasLayoverData) {
                // Clock icon position (top-right of port)
                float clockX = pos.x + portRadius - 2;
                float clockY = pos.y - portRadius - 2;
                
                // Clock face (small circle)
                sf::CircleShape clockFace(6);
                clockFace.setOrigin(6, 6);
                clockFace.setPosition(clockX, clockY);
                clockFace.setFillColor(sf::Color(30, 60, 90, 230));
                clockFace.setOutlineThickness(1.5f);
                clockFace.setOutlineColor(sf::Color(255, 183, 3, 220)); // Gold outline
                window.draw(clockFace);
                
                // Clock hands
                float clockTime = portDockingEvent.waitHours;
                float hourAngle = (clockTime / 12.0f) * 360.0f - 90.0f;
                float minuteAngle = fmod(clockTime, 1.0f) * 360.0f - 90.0f;
                
                // Hour hand
                sf::RectangleShape hourHand(sf::Vector2f(3.5f, 1.5f));
                hourHand.setOrigin(0, 0.75f);
                hourHand.setPosition(clockX, clockY);
                hourHand.setRotation(hourAngle);
                hourHand.setFillColor(UITheme::ArcticWhite);
                window.draw(hourHand);
                
                // Minute hand
                sf::RectangleShape minuteHand(sf::Vector2f(4.5f, 1.0f));
                minuteHand.setOrigin(0, 0.5f);
                minuteHand.setPosition(clockX, clockY);
                minuteHand.setRotation(minuteAngle);
                minuteHand.setFillColor(UITheme::MaritimeTeal);
                window.draw(minuteHand);
                
                // Center dot
                sf::CircleShape centerDot(1.2f);
                centerDot.setOrigin(1.2f, 1.2f);
                centerDot.setPosition(clockX, clockY);
                centerDot.setFillColor(UITheme::PortGold);
                window.draw(centerDot);
            }
            
            // Draw detailed port hover tooltip with port charges AND layover info
            if (portHovered) {
                // Determine tooltip height based on available data
                float tooltipHeight = hasLayoverData ? 135.0f : 75.0f;
                
                sf::RectangleShape portTooltip(sf::Vector2f(185, tooltipHeight));
                portTooltip.setPosition(pos.x + portRadius + 5, pos.y + 15);
                portTooltip.setFillColor(sf::Color(15, 30, 55, 245));
                portTooltip.setOutlineThickness(1);
                portTooltip.setOutlineColor(hasLayoverData ? UITheme::PortGold : UITheme::MaritimeTeal);
                window.draw(portTooltip);
                
                sf::Text portInfo;
                portInfo.setFont(font);
                portInfo.setCharacterSize(scaledFont(11, FONT_SCALE));
                portInfo.setFillColor(UITheme::TextPrimary);
                portInfo.setLineSpacing(1.3f);
                
                string infoStr = portsToRender[i] + "\n";
                infoStr += "Dock charge: $" + to_string((int)renderVertex.dockChargePerDay) + "/day\n";
                infoStr += "Outbound routes: " + to_string(renderVertex.edges.getSize()) + "\n";
                infoStr += "Queue size: " + to_string(renderVertex.dockQueue.size());
                if (renderVertex.dockQueue.size() > 0) {
                    infoStr += " (congested)";
                }
                
                // Add layover information if available
                if (hasLayoverData) {
                    infoStr += "\n\n--- LAYOVER INFO ---\n";
                    infoStr += "Arrival: " + portDockingEvent.arrival.toString() + "\n";
                    infoStr += "Wait time: " + to_string((int)portDockingEvent.waitHours) + "h " + 
                               to_string((int)((portDockingEvent.waitHours - (int)portDockingEvent.waitHours) * 60)) + "m\n";
                    
                    // Calculate service duration
                    double serviceHours = dateTimeToHours(portDockingEvent.serviceEnd) - 
                                         dateTimeToHours(portDockingEvent.serviceStart);
                    if (serviceHours < 0) serviceHours = 0;
                    infoStr += "Service: " + to_string((int)serviceHours) + "h " +
                               to_string((int)((serviceHours - (int)serviceHours) * 60)) + "m\n";
                    
                    // Calculate layover charge
                    double totalLayover = portDockingEvent.waitHours + serviceHours;
                    double charge = 0;
                    if (totalLayover > 12.0) {
                        charge = (totalLayover / 24.0) * renderVertex.dockChargePerDay;
                    }
                    infoStr += "Charge: $" + to_string((int)charge);
                }
                
                portInfo.setString(infoStr);
                portInfo.setPosition(pos.x + portRadius + 10, pos.y + 18);
                window.draw(portInfo);
                
                // Draw clock icon in tooltip header if layover data exists
                if (hasLayoverData) {
                    sf::CircleShape tooltipClock(8);
                    tooltipClock.setOrigin(8, 8);
                    tooltipClock.setPosition(pos.x + portRadius + 170, pos.y + 28);
                    tooltipClock.setFillColor(sf::Color(40, 70, 100));
                    tooltipClock.setOutlineThickness(2);
                    tooltipClock.setOutlineColor(UITheme::PortGold);
                    window.draw(tooltipClock);
                    
                    // Clock hands for tooltip
                    sf::RectangleShape tHourHand(sf::Vector2f(5, 2));
                    tHourHand.setOrigin(0, 1);
                    tHourHand.setPosition(pos.x + portRadius + 170, pos.y + 28);
                    tHourHand.setRotation(-45);
                    tHourHand.setFillColor(UITheme::ArcticWhite);
                    window.draw(tHourHand);
                    
                    sf::RectangleShape tMinHand(sf::Vector2f(6, 1.5f));
                    tMinHand.setOrigin(0, 0.75f);
                    tMinHand.setPosition(pos.x + portRadius + 170, pos.y + 28);
                    tMinHand.setRotation(60);
                    tMinHand.setFillColor(UITheme::MaritimeTeal);
                    window.draw(tMinHand);
                }
            }
            
            // Draw special icon for filtered company's main ports
            if (useSubgraph && !companyFilter.empty()) {
                bool hasCompanyRoutes = false;
                for (int e = 0; e < renderVertex.edges.getSize(); e++) {
                    if (renderVertex.edges[e].company == companyFilter) {
                        hasCompanyRoutes = true;
                        break;
                    }
                }
                if (hasCompanyRoutes) {
                    sf::CircleShape companyMarker(4);
                    companyMarker.setPosition(pos.x - portRadius - 8, pos.y - portRadius);
                    companyMarker.setFillColor(UITheme::PortGold);
                    companyMarker.setOutlineThickness(1);
                    companyMarker.setOutlineColor(sf::Color::White);
                    window.draw(companyMarker);
                }
            }
        }
        
        // Feature 17: Enhanced Ship Simulation Animation with Layover Behavior
        if (shipSim.isActive && !computedPath.path.isEmpty()) {
            LinkedListNode<string>* legNode = computedPath.path.getHead();
            int legCount = 0;
            while (legNode && legNode->next) {
                legCount++;
                legNode = legNode->next;
            }
            shipSim.setTotalLegs(legCount);

            if (shipSim.currentLeg < legCount) {
                legNode = computedPath.path.getHead();
                for (int i = 0; i < shipSim.currentLeg && legNode; i++) {
                    legNode = legNode->next;
                }

                if (legNode && legNode->next) {
                    string fromPort = legNode->data;
                    string toPort = legNode->next->data;

                    Graph* posGraph = graph.hasVertex(fromPort) ? &graph : &filteredGraph;
                    if (posGraph->hasVertex(fromPort) && posGraph->hasVertex(toPort)) {
                        sf::Vector2f fromPos = posGraph->getVertex(fromPort).pos;
                        sf::Vector2f toPos = posGraph->getVertex(toPort).pos;

                        // Update ship position with smooth animation
                        shipSim.update(1.0f / 60.0f, fromPos, toPos);
                        
                        // Draw animated route line (pulsing effect on current leg)
                        float pulseAlpha = 150 + 80 * sin(shipSim.legClock.getElapsedTime().asSeconds() * 4.0f);
                        
                        // Draw traveled portion of route (brighter)
                        sf::Vertex traveledLine[] = {
                            sf::Vertex(fromPos, sf::Color(0, 255, 150, 200)),
                            sf::Vertex(shipSim.position, sf::Color(0, 255, 150, 200))
                        };
                        window.draw(traveledLine, 2, sf::Lines);
                        
                        // Draw remaining portion of route (dimmer)
                        sf::Vertex remainingLine[] = {
                            sf::Vertex(shipSim.position, sf::Color(100, 200, 180, 100)),
                            sf::Vertex(toPos, sf::Color(100, 200, 180, 100))
                        };
                        window.draw(remainingLine, 2, sf::Lines);
                        
                        // Draw destination marker (pulsing circle)
                        float destPulse = 8.0f + 3.0f * sin(shipSim.legClock.getElapsedTime().asSeconds() * 3.0f);
                        sf::CircleShape destMarker(destPulse);
                        destMarker.setOrigin(destPulse, destPulse);
                        destMarker.setPosition(toPos);
                        destMarker.setFillColor(sf::Color(0, 255, 180, 60));
                        destMarker.setOutlineThickness(2);
                        destMarker.setOutlineColor(sf::Color(0, 255, 180, 150));
                        window.draw(destMarker);
                        
                        // ==================== LAYOVER/DOCKING ANIMATION ====================
                        if (shipSim.state == ShipState::DOCKED) {
                            // Draw DOCKING label above ship
                            sf::Text dockingLabel;
                            dockingLabel.setFont(font);
                            dockingLabel.setCharacterSize(12);
                            dockingLabel.setStyle(sf::Text::Bold);
                            dockingLabel.setFillColor(sf::Color(255, 183, 3, 220));
                            dockingLabel.setString("DOCKING");
                            sf::FloatRect dockBounds = dockingLabel.getLocalBounds();
                            dockingLabel.setPosition(shipSim.position.x - dockBounds.width / 2, 
                                                     shipSim.position.y - 55);
                            
                            // Animated background for docking label
                            float dockPulse = 0.7f + 0.3f * sin(shipSim.stateTimer * 3.0f);
                            sf::RectangleShape dockBg(sf::Vector2f(dockBounds.width + 16, 20));
                            dockBg.setPosition(shipSim.position.x - dockBounds.width / 2 - 8, 
                                               shipSim.position.y - 58);
                            dockBg.setFillColor(sf::Color(40, 60, 90, (sf::Uint8)(200 * dockPulse)));
                            dockBg.setOutlineThickness(2);
                            dockBg.setOutlineColor(sf::Color(255, 183, 3, (sf::Uint8)(220 * dockPulse)));
                            window.draw(dockBg);
                            window.draw(dockingLabel);
                            
                            // ==================== CRANE ANIMATION ====================
                            // Draw animated crane at port
                            float craneTime = shipSim.stateTimer;
                            float craneSwing = sin(craneTime * 2.0f) * 25.0f;  // Crane arm swings
                            
                            // Crane base (tower)
                            sf::RectangleShape craneBase(sf::Vector2f(8, 40));
                            craneBase.setOrigin(4, 40);
                            craneBase.setPosition(toPos.x + 25, toPos.y);
                            craneBase.setFillColor(sf::Color(255, 140, 0, 200));
                            craneBase.setOutlineThickness(1);
                            craneBase.setOutlineColor(sf::Color(200, 100, 0));
                            window.draw(craneBase);
                            
                            // Crane arm (rotating)
                            sf::RectangleShape craneArm(sf::Vector2f(35, 4));
                            craneArm.setOrigin(5, 2);
                            craneArm.setPosition(toPos.x + 25, toPos.y - 38);
                            craneArm.setRotation(-20 + craneSwing);
                            craneArm.setFillColor(sf::Color(255, 183, 3, 200));
                            craneArm.setOutlineThickness(1);
                            craneArm.setOutlineColor(sf::Color(200, 140, 0));
                            window.draw(craneArm);
                            
                            // Crane hook/cable
                            float hookAngle = (-20 + craneSwing) * 3.14159265f / 180.0f;
                            float hookX = toPos.x + 25 + cos(hookAngle) * 30;
                            float hookY = toPos.y - 38 + sin(hookAngle) * 30;
                            sf::Vertex cable[] = {
                                sf::Vertex(sf::Vector2f(toPos.x + 25 + cos(hookAngle) * 25, 
                                                        toPos.y - 38 + sin(hookAngle) * 25), 
                                           sf::Color(100, 100, 100)),
                                sf::Vertex(sf::Vector2f(hookX, hookY + 15 + sin(craneTime * 4.0f) * 3), 
                                           sf::Color(100, 100, 100))
                            };
                            window.draw(cable, 2, sf::Lines);
                            
                            // Container being moved
                            float containerBob = sin(craneTime * 4.0f) * 2.0f;
                            sf::RectangleShape container(sf::Vector2f(12, 8));
                            container.setOrigin(6, 0);
                            container.setPosition(hookX, hookY + 15 + containerBob);
                            container.setFillColor(sf::Color(220, 80, 60, 200));
                            container.setOutlineThickness(1);
                            container.setOutlineColor(sf::Color(180, 50, 30));
                            window.draw(container);
                            
                            // ==================== LAYOVER INFO POPUP ====================
                            float popupX = shipSim.position.x + 40;
                            float popupY = shipSim.position.y - 80;
                            
                            sf::RectangleShape layoverPopup(sf::Vector2f(160, 95));
                            layoverPopup.setPosition(popupX, popupY);
                            layoverPopup.setFillColor(sf::Color(15, 30, 50, 240));
                            layoverPopup.setOutlineThickness(2);
                            layoverPopup.setOutlineColor(sf::Color(255, 183, 3, 200));
                            window.draw(layoverPopup);
                            
                            // Clock emoji and title
                            sf::Text layoverTitle;
                            layoverTitle.setFont(font);
                            layoverTitle.setCharacterSize(10);
                            layoverTitle.setStyle(sf::Text::Bold);
                            layoverTitle.setFillColor(sf::Color(255, 183, 3));
                            layoverTitle.setString("LAYOVER AT " + toPort);
                            layoverTitle.setPosition(popupX + 8, popupY + 5);
                            window.draw(layoverTitle);
                            
                            // Get layover data from docking timeline
                            double waitHrs = 0, svcHrs = 0;
                            DateTime arrTime, depTime;
                            for (int d = 0; d < dockingTimeline.getSize(); d++) {
                                if (dockingTimeline[d].port == toPort) {
                                    waitHrs = dockingTimeline[d].waitHours;
                                    svcHrs = dateTimeToHours(dockingTimeline[d].serviceEnd) - 
                                             dateTimeToHours(dockingTimeline[d].serviceStart);
                                    arrTime = dockingTimeline[d].arrival;
                                    depTime = dockingTimeline[d].serviceEnd;
                                    break;
                                }
                            }
                            
                            sf::Text layoverInfo;
                            layoverInfo.setFont(font);
                            layoverInfo.setCharacterSize(9);
                            layoverInfo.setFillColor(UITheme::TextPrimary);
                            layoverInfo.setLineSpacing(1.3f);
                            
                            string infoStr = "Arrival: " + arrTime.toString() + "\n";
                            infoStr += "Waiting: " + to_string((int)waitHrs) + "h " + 
                                       to_string((int)((waitHrs - (int)waitHrs) * 60)) + "m\n";
                            infoStr += "Service: " + to_string((int)svcHrs) + "h " +
                                       to_string((int)((svcHrs - (int)svcHrs) * 60)) + "m\n";
                            infoStr += "Departure: " + depTime.toString();
                            layoverInfo.setString(infoStr);
                            layoverInfo.setPosition(popupX + 8, popupY + 22);
                            window.draw(layoverInfo);
                            
                            // Timer countdown bar
                            float timerProgress = shipSim.getLayoverProgress();
                            sf::RectangleShape timerBg(sf::Vector2f(144, 8));
                            timerBg.setPosition(popupX + 8, popupY + 80);
                            timerBg.setFillColor(sf::Color(40, 60, 80));
                            window.draw(timerBg);
                            
                            sf::RectangleShape timerBar(sf::Vector2f(144 * timerProgress, 8));
                            timerBar.setPosition(popupX + 8, popupY + 80);
                            timerBar.setFillColor(sf::Color(0, 200, 150));
                            window.draw(timerBar);
                        }
                        
                        // ==================== DEPARTING ANIMATION ====================
                        if (shipSim.state == ShipState::DEPARTING && shipSim.currentLeg > 0) {
                            sf::Text departLabel;
                            departLabel.setFont(font);
                            departLabel.setCharacterSize(11);
                            departLabel.setStyle(sf::Text::Bold);
                            departLabel.setFillColor(sf::Color(0, 255, 150, 220));
                            departLabel.setString("DEPARTING");
                            sf::FloatRect depBounds = departLabel.getLocalBounds();
                            departLabel.setPosition(shipSim.position.x - depBounds.width / 2, 
                                                    shipSim.position.y - 50);
                            
                            sf::RectangleShape depBg(sf::Vector2f(depBounds.width + 12, 18));
                            depBg.setPosition(shipSim.position.x - depBounds.width / 2 - 6, 
                                              shipSim.position.y - 52);
                            depBg.setFillColor(sf::Color(20, 50, 40, 200));
                            depBg.setOutlineThickness(1);
                            depBg.setOutlineColor(sf::Color(0, 255, 150, 180));
                            window.draw(depBg);
                            window.draw(departLabel);
                            
                            // Intensify wake trail during departure
                            for (int w = 0; w < 6; w++) {
                                float wakeIntensity = (1.0f - shipSim.stateTimer / 2.0f) * 0.5f;
                                sf::CircleShape boostWake(4.0f - w * 0.5f);
                                boostWake.setOrigin(4.0f - w * 0.5f, 4.0f - w * 0.5f);
                                boostWake.setPosition(shipSim.position.x - (w + 1) * 8, 
                                                      shipSim.position.y + sin(shipSim.stateTimer * 10 + w) * 3);
                                boostWake.setFillColor(sf::Color(180, 240, 255, (sf::Uint8)(150 * wakeIntensity)));
                                window.draw(boostWake);
                            }
                        }
                        
                        // Draw the enhanced ship sprite
                        shipSim.sprite.draw(window);
                        
                        // ==================== VISUAL INDICATORS PANEL ====================
                        // Draw comprehensive ship info panel (scaled for resolution)
                        float panelWidth = 140 * SCALE;
                        float panelHeight = 65 * SCALE;
                        float infoX = shipSim.position.x - panelWidth / 2;
                        float infoY = shipSim.position.y + 30 * SCALE;
                        
                        sf::RectangleShape infoPanel(sf::Vector2f(panelWidth, panelHeight));
                        infoPanel.setPosition(infoX, infoY);
                        infoPanel.setFillColor(sf::Color(10, 25, 45, 220));
                        infoPanel.setOutlineThickness(1);
                        infoPanel.setOutlineColor(sf::Color(0, 173, 181, 150));
                        window.draw(infoPanel);
                        
                        float lineHeight = 13 * SCALE;
                        int infoFontSize = scaledFont(10, FONT_SCALE);
                        
                        // Leg indicator
                        sf::Text legText;
                        legText.setFont(font);
                        legText.setCharacterSize(infoFontSize);
                        legText.setFillColor(sf::Color(255, 255, 255, 220));
                        legText.setString("Leg " + to_string(shipSim.currentLeg + 1) + "/" + to_string(legCount));
                        legText.setPosition(infoX + 5 * SCALE, infoY + 3 * SCALE);
                        window.draw(legText);
                        
                        // Progress percentage
                        sf::Text progressText;
                        progressText.setFont(font);
                        progressText.setCharacterSize(infoFontSize);
                        progressText.setFillColor(sf::Color(0, 255, 180, 220));
                        progressText.setString(to_string((int)(shipSim.progress * 100)) + "%");
                        progressText.setPosition(infoX + panelWidth - 35 * SCALE, infoY + 3 * SCALE);
                        window.draw(progressText);
                        
                        // Speed indicator
                        sf::Text speedText;
                        speedText.setFont(font);
                        speedText.setCharacterSize(scaledFont(9, FONT_SCALE));
                        speedText.setFillColor(UITheme::TextSecondary);
                        speedText.setString("Speed: " + to_string((int)shipSim.currentSpeedKnots) + " kn");
                        speedText.setPosition(infoX + 5 * SCALE, infoY + lineHeight + 3 * SCALE);
                        window.draw(speedText);
                        
                        // Distance remaining
                        sf::Text distText;
                        distText.setFont(font);
                        distText.setCharacterSize(scaledFont(9, FONT_SCALE));
                        distText.setFillColor(UITheme::TextSecondary);
                        distText.setString("Dist: " + to_string((int)shipSim.distanceRemaining) + " nm");
                        distText.setPosition(infoX + 5 * SCALE, infoY + 2 * lineHeight + 3 * SCALE);
                        window.draw(distText);
                        
                        // ETA
                        sf::Text etaText;
                        etaText.setFont(font);
                        etaText.setCharacterSize(scaledFont(9, FONT_SCALE));
                        etaText.setFillColor(UITheme::MaritimeTeal);
                        int etaMins = (int)max(0.0f, shipSim.etaMinutes);
                        int etaHrs = etaMins / 60;
                        etaMins = etaMins % 60;
                        etaText.setString("ETA: " + to_string(etaHrs) + "h " + to_string(etaMins) + "m");
                        etaText.setPosition(infoX + 5 * SCALE, infoY + 3 * lineHeight + 3 * SCALE);
                        window.draw(etaText);
                        
                        // State indicator
                        sf::Text stateText;
                        stateText.setFont(font);
                        stateText.setCharacterSize(scaledFont(9, FONT_SCALE));
                        sf::Color stateColor = UITheme::TextSecondary;
                        if (shipSim.state == ShipState::DOCKED) stateColor = sf::Color(255, 183, 3);
                        else if (shipSim.state == ShipState::DEPARTING) stateColor = sf::Color(0, 255, 150);
                        else if (shipSim.state == ShipState::ARRIVING) stateColor = sf::Color(255, 200, 100);
                        stateText.setFillColor(stateColor);
                        stateText.setString(shipSim.getStateName());
                        stateText.setPosition(infoX + panelWidth - 55 * SCALE, infoY + 3 * lineHeight + 3 * SCALE);
                        window.draw(stateText);

                        // ==================== LAYOVER STATE MANAGEMENT ====================
                        // Handle transition when arriving at port
                        if (shipSim.progress >= 1.0f && shipSim.state != ShipState::DOCKED) {
                            // Check if there's layover data for this port
                            bool hasLayover = false;
                            double waitHrs = 0, svcHrs = 0;
                            DateTime arrTime, depTime;
                            for (int d = 0; d < dockingTimeline.getSize(); d++) {
                                if (dockingTimeline[d].port == toPort) {
                                    hasLayover = true;
                                    waitHrs = dockingTimeline[d].waitHours;
                                    svcHrs = dateTimeToHours(dockingTimeline[d].serviceEnd) - 
                                             dateTimeToHours(dockingTimeline[d].serviceStart);
                                    arrTime = dockingTimeline[d].arrival;
                                    depTime = dockingTimeline[d].serviceEnd;
                                    break;
                                }
                            }
                            
                            if (hasLayover && shipSim.currentLeg < legCount - 1) {
                                // Begin docking at this port
                                shipSim.beginDocking(toPort, waitHrs, svcHrs, arrTime, depTime);
                            } else {
                                // No layover or last leg - advance immediately
                                if (!shipSim.advanceToNextLeg(legCount)) {
                                    shipSim.stop();
                                    cout << "Ship Simulation: VOYAGE COMPLETE!" << endl;
                                }
                            }
                        }
                        
                        // Handle departure after layover complete
                        if (shipSim.state == ShipState::DOCKED && 
                            shipSim.stateTimer >= shipSim.layoverDuration) {
                            if (!shipSim.advanceToNextLeg(legCount)) {
                                shipSim.stop();
                                cout << "Ship Simulation: VOYAGE COMPLETE!" << endl;
                            }
                        }
                    }
                }
            }
        }
        
        // ==================== CONNECTING LEG TRANSITIONS ====================
        // Draw dashed lines between completed legs and transition markers
        if (shipSim.isActive && !computedPath.path.isEmpty() && computedPath.path.size() > 2) {
            LinkedListNode<string>* node = computedPath.path.getHead();
            int legIdx = 0;
            
            while (node && node->next) {
                string fromPortName = node->data;
                string toPortName = node->next->data;
                
                Graph* posGraph = graph.hasVertex(fromPortName) ? &graph : &filteredGraph;
                
                // Draw completed legs with dashed orange transition overlay
                if (legIdx < shipSim.currentLeg && posGraph->hasVertex(fromPortName) && posGraph->hasVertex(toPortName)) {
                    sf::Vector2f from = posGraph->getVertex(fromPortName).pos;
                    sf::Vector2f to = posGraph->getVertex(toPortName).pos;
                    
                    // Draw dashed line for completed leg transitions
                    sf::Vector2f dir = to - from;
                    float len = sqrt(dir.x * dir.x + dir.y * dir.y);
                    int segments = (int)(len / 15);  // Dash every 15 pixels
                    if (segments < 2) segments = 2;
                    
                    // Animated dash offset for "moving" effect
                    float dashOffset = fmod(shipSim.legClock.getElapsedTime().asSeconds() * 30.0f, 15.0f) / 15.0f;
                    
                    for (int seg = 0; seg < segments; seg += 2) {
                        float t1 = (seg + dashOffset) / (float)segments;
                        float t2 = min((seg + 1 + dashOffset) / (float)segments, 1.0f);
                        if (t1 >= 1.0f) continue;
                        
                        sf::Vertex dash[] = {
                            sf::Vertex(from + dir * t1, sf::Color(255, 165, 0, 180)),  // Orange
                            sf::Vertex(from + dir * t2, sf::Color(255, 200, 50, 180))  // Yellow-orange
                        };
                        window.draw(dash, 2, sf::Lines);
                    }
                    
                    // Draw transition marker at the waypoint port
                    float transTime = shipSim.legClock.getElapsedTime().asSeconds();
                    float transPulse = 6.0f + 2.0f * sin(transTime * 2.0f);
                    
                    sf::CircleShape transMarker(transPulse);
                    transMarker.setOrigin(transPulse, transPulse);
                    transMarker.setPosition(to);
                    transMarker.setFillColor(sf::Color(255, 180, 50, 100));
                    transMarker.setOutlineThickness(2);
                    transMarker.setOutlineColor(sf::Color(255, 200, 100, 180));
                    window.draw(transMarker);
                    
                    // "LAYOVER TRANSITION" label at midpoint of completed leg
                    if (legIdx == shipSim.currentLeg - 1) {
                        sf::Vector2f midPoint = (from + to) * 0.5f;
                        
                        sf::Text transLabel;
                        transLabel.setFont(font);
                        transLabel.setCharacterSize(9);
                        transLabel.setFillColor(sf::Color(255, 165, 0, 220));
                        transLabel.setString("LAYOVER TRANSITION");
                        sf::FloatRect tBounds = transLabel.getLocalBounds();
                        transLabel.setPosition(midPoint.x - tBounds.width / 2, midPoint.y + 12);
                        
                        // Background for label
                        sf::RectangleShape labelBg(sf::Vector2f(tBounds.width + 10, 16));
                        labelBg.setPosition(midPoint.x - tBounds.width / 2 - 5, midPoint.y + 10);
                        labelBg.setFillColor(sf::Color(30, 20, 10, 200));
                        labelBg.setOutlineThickness(1);
                        labelBg.setOutlineColor(sf::Color(255, 165, 0, 150));
                        window.draw(labelBg);
                        window.draw(transLabel);
                    }
                }
                
                node = node->next;
                legIdx++;
            }
        }
        
        // Draw edge hover tooltip (in canvas view)
        if (showEdgeHover) {
            sf::RectangleShape tooltipBg(sf::Vector2f(180, 95));
            tooltipBg.setPosition(edgeHoverPos.x + 10, edgeHoverPos.y - 50);
            tooltipBg.setFillColor(sf::Color(15, 30, 55, 240));
            tooltipBg.setOutlineThickness(1);
            tooltipBg.setOutlineColor(UITheme::MaritimeTeal);
            window.draw(tooltipBg);
            
            sf::Text tooltipText;
            tooltipText.setFont(font);
            tooltipText.setCharacterSize(9);
            tooltipText.setFillColor(UITheme::TextPrimary);
            tooltipText.setLineSpacing(1.2f);
            
            string tooltipStr = hoveredEdgeFrom + " -> " + hoveredEdgeTo + "\n";
            tooltipStr += "Company: " + hoveredEdgeData.company + "\n";
            tooltipStr += "Cost: $" + to_string((int)hoveredEdgeData.cost) + "\n";
            tooltipStr += "Date: " + hoveredEdgeData.date.toString() + "\n";
            tooltipStr += "Time: " + hoveredEdgeData.depart.toString() + "-" + hoveredEdgeData.arrive.toString() + "\n";
            
            // Weather risk description
            string weatherStr = "Weather: ";
            switch(hoveredEdgeData.weatherRisk) {
                case 0: weatherStr += "Calm"; break;
                case 1: weatherStr += "Light winds"; break;
                case 2: weatherStr += "Moderate"; break;
                case 3: weatherStr += "Rough seas"; break;
                case 4: weatherStr += "STORM WARNING"; break;
                case 5: weatherStr += "SEVERE STORM"; break;
                default: weatherStr += "Unknown";
            }
            tooltipStr += weatherStr;
            
            tooltipText.setString(tooltipStr);
            tooltipText.setPosition(edgeHoverPos.x + 15, edgeHoverPos.y - 45);
            window.draw(tooltipText);
        }
        
        // Reset to default view for UI elements
        window.setView(window.getDefaultView());
        
        // ==================== LEGEND PANEL ====================
        if (showLegend) {
            float legendWidth = 170 * SCALE;
            float legendHeight = 140 * SCALE;
            float legendX = SIDEBAR_WIDTH + 15 * SCALE;
            float legendY = HEIGHT - BOTTOM_BAR_HEIGHT - legendHeight - 10 * SCALE;
            
            sf::RectangleShape legendBg(sf::Vector2f(legendWidth, legendHeight));
            legendBg.setPosition(legendX, legendY);
            legendBg.setFillColor(sf::Color(15, 30, 55, 220));
            legendBg.setOutlineThickness(1);
            legendBg.setOutlineColor(UITheme::MaritimeTeal);
            window.draw(legendBg);
            
            sf::Text legendTitle;
            legendTitle.setFont(font);
            legendTitle.setCharacterSize(scaledFont(12, FONT_SCALE));
            legendTitle.setFillColor(UITheme::MaritimeTeal);
            legendTitle.setString("WEATHER LEGEND");
            legendTitle.setPosition(legendX + 8 * SCALE, legendY + 8 * SCALE);
            window.draw(legendTitle);
            
            // Legend items
            const char* weatherNames[] = {"Calm", "Light", "Moderate", "Rough", "Storm", "Severe"};
            sf::Color weatherColors[] = {
                sf::Color(0, 173, 181),      // Calm
                sf::Color(100, 200, 180),    // Light
                sf::Color(255, 183, 3),      // Moderate
                sf::Color(255, 140, 0),      // Rough
                sf::Color(255, 80, 80),      // Storm
                sf::Color(180, 0, 0)         // Severe
            };
            
            float itemHeight = 18 * SCALE;
            for (int i = 0; i < 6; i++) {
                float itemY = legendY + 28 * SCALE + i * itemHeight;
                
                sf::RectangleShape colorBox(sf::Vector2f(14 * SCALE, 12 * SCALE));
                colorBox.setPosition(legendX + 10 * SCALE, itemY);
                colorBox.setFillColor(weatherColors[i]);
                window.draw(colorBox);
                
                sf::Text itemText;
                itemText.setFont(font);
                itemText.setCharacterSize(scaledFont(11, FONT_SCALE));
                itemText.setFillColor(UITheme::TextSecondary);
                itemText.setString(weatherNames[i]);
                itemText.setPosition(legendX + 30 * SCALE, itemY - 2 * SCALE);
                window.draw(itemText);
            }
        }

        // ==================== ACTIVE FILTERS INDICATOR ====================
        // Show active filters on the map canvas
        bool hasActiveFilters = filterByWeather || !companyFilter.empty() || 
                               (routePrefs.filterByPorts && routePrefs.avoidPorts.getSize() > 0);
        
        if (hasActiveFilters) {
            float filterPanelX = SIDEBAR_WIDTH + 15 * SCALE;
            float filterPanelY = TOP_BAR_HEIGHT + 15 * SCALE;
            
            // Count active filters
            int filterCount = 0;
            if (filterByWeather) filterCount++;
            if (!companyFilter.empty()) filterCount++;
            if (routePrefs.filterByPorts && routePrefs.avoidPorts.getSize() > 0) filterCount++;
            
            float panelHeight = 35 * SCALE + filterCount * 22 * SCALE;
            
            sf::RectangleShape filterPanel(sf::Vector2f(200 * SCALE, panelHeight));
            filterPanel.setPosition(filterPanelX, filterPanelY);
            filterPanel.setFillColor(sf::Color(20, 35, 55, 230));
            filterPanel.setOutlineThickness(2);
            filterPanel.setOutlineColor(sf::Color(255, 183, 3, 180));
            window.draw(filterPanel);
            
            // Title
            sf::Text filterTitle;
            filterTitle.setFont(font);
            filterTitle.setCharacterSize(scaledFont(12, FONT_SCALE));
            filterTitle.setStyle(sf::Text::Bold);
            filterTitle.setFillColor(sf::Color(255, 183, 3));
            filterTitle.setString("ACTIVE FILTERS");
            filterTitle.setPosition(filterPanelX + 10 * SCALE, filterPanelY + 8 * SCALE);
            window.draw(filterTitle);
            
            float filterY = filterPanelY + 30 * SCALE;
            
            // Weather filter indicator
            if (filterByWeather) {
                sf::CircleShape weatherDot(5 * SCALE);
                weatherDot.setPosition(filterPanelX + 10 * SCALE, filterY + 2 * SCALE);
                weatherDot.setFillColor(sf::Color(255, 100, 100));
                window.draw(weatherDot);
                
                sf::Text weatherText;
                weatherText.setFont(font);
                weatherText.setCharacterSize(scaledFont(10, FONT_SCALE));
                weatherText.setFillColor(UITheme::TextPrimary);
                weatherText.setString("Weather: Max Risk " + to_string(maxWeatherRisk));
                weatherText.setPosition(filterPanelX + 25 * SCALE, filterY);
                window.draw(weatherText);
                filterY += 22 * SCALE;
            }
            
            // Company filter indicator
            if (!companyFilter.empty()) {
                sf::CircleShape companyDot(5 * SCALE);
                companyDot.setPosition(filterPanelX + 10 * SCALE, filterY + 2 * SCALE);
                companyDot.setFillColor(sf::Color(255, 200, 50));
                window.draw(companyDot);
                
                sf::Text companyText;
                companyText.setFont(font);
                companyText.setCharacterSize(scaledFont(10, FONT_SCALE));
                companyText.setFillColor(UITheme::TextPrimary);
                string companyStr = companyFilter.length() > 15 ? companyFilter.substr(0, 15) + "..." : companyFilter;
                companyText.setString("Company: " + companyStr);
                companyText.setPosition(filterPanelX + 25 * SCALE, filterY);
                window.draw(companyText);
                filterY += 22 * SCALE;
            }
            
            // Avoided ports indicator
            if (routePrefs.filterByPorts && routePrefs.avoidPorts.getSize() > 0) {
                sf::CircleShape avoidDot(5 * SCALE);
                avoidDot.setPosition(filterPanelX + 10 * SCALE, filterY + 2 * SCALE);
                avoidDot.setFillColor(sf::Color(180, 80, 80));
                window.draw(avoidDot);
                
                sf::Text avoidText;
                avoidText.setFont(font);
                avoidText.setCharacterSize(scaledFont(10, FONT_SCALE));
                avoidText.setFillColor(UITheme::TextPrimary);
                avoidText.setString("Avoiding: " + to_string(routePrefs.avoidPorts.getSize()) + " port(s)");
                avoidText.setPosition(filterPanelX + 25 * SCALE, filterY);
                window.draw(avoidText);
            }
        }

        // ==================== RIGHT PANEL ====================
        sf::RectangleShape rightPanel(sf::Vector2f((float)RIGHT_PANEL_WIDTH, (float)(HEIGHT - TOP_BAR_HEIGHT - BOTTOM_BAR_HEIGHT)));
        rightPanel.setPosition((float)(WIDTH - RIGHT_PANEL_WIDTH), (float)TOP_BAR_HEIGHT);
        rightPanel.setFillColor(UITheme::PanelBackground);
        window.draw(rightPanel);
        
        float rightPanelX = WIDTH - RIGHT_PANEL_WIDTH + 15 * SCALE;
        float rightPanelY = TOP_BAR_HEIGHT + 20 * SCALE;
        
        // Route Summary Section - scaled for fullscreen
        sf::Text routeSummaryTitle;
        routeSummaryTitle.setFont(font);
        routeSummaryTitle.setCharacterSize(scaledFont(15, FONT_SCALE));
        routeSummaryTitle.setFillColor(UITheme::MaritimeTeal);
        routeSummaryTitle.setString("ROUTE SUMMARY");
        routeSummaryTitle.setPosition(rightPanelX, rightPanelY);
        window.draw(routeSummaryTitle);
        rightPanelY += 30 * SCALE;

        if (visitedNodes.getSize() > 0) {
            sf::Text traceInfo;
            traceInfo.setFont(font);
            traceInfo.setCharacterSize(scaledFont(11, FONT_SCALE));
            traceInfo.setFillColor(showAlgorithmTimeline ? UITheme::SuccessGreen : UITheme::TextSecondary);
            string traceStr = string("Trace [T]: ") + (showAlgorithmTimeline ? "ON" : "OFF");
            traceStr += "  Step " + to_string(animationStep) + "/" + to_string(visitedNodes.getSize());
            traceStr += "  (, / . to scrub)";
            traceInfo.setString(traceStr);
            traceInfo.setPosition(rightPanelX, rightPanelY);
            window.draw(traceInfo);
            rightPanelY += 22 * SCALE;
        }
        
        if (!computedPath.path.isEmpty()) {
            if (useSubgraph && !companyFilter.empty()) {
                sf::Text filterInfo;
                filterInfo.setFont(font);
                filterInfo.setCharacterSize(scaledFont(11, FONT_SCALE));
                filterInfo.setFillColor(UITheme::TextSecondary);
                filterInfo.setString("Subgraph: " + companyFilter);
                filterInfo.setPosition(rightPanelX, rightPanelY);
                window.draw(filterInfo);
                rightPanelY += 20 * SCALE;
            }
            // Draw route path - with word wrapping for panel
            sf::Text routePath;
            routePath.setFont(font);
            routePath.setCharacterSize(scaledFont(12, FONT_SCALE));
            routePath.setFillColor(UITheme::TextPrimary);
            routePath.setLineSpacing(1.2f);
            string pathStr = "";
            LinkedListNode<string>* node = computedPath.path.getHead();
            int pathCount = 0;
            while (node) {
                if (pathCount > 0) pathStr += " → ";
                pathStr += node->data;
                node = node->next;
                pathCount++;
            }
            routePath.setString(pathStr);
            // Wrap text if too long
            sf::FloatRect pathBounds = routePath.getLocalBounds();
            float maxPathWidth = RIGHT_PANEL_WIDTH - 30 * SCALE;
            if (pathBounds.width > maxPathWidth) {
                // Split into multiple lines
                string wrappedPath = "";
                string currentLine = "";
                node = computedPath.path.getHead();
                while (node) {
                    string portName = node->data;
                    string testLine = currentLine.empty() ? portName : currentLine + " → " + portName;
                    sf::Text testText;
                    testText.setFont(font);
                    testText.setCharacterSize(scaledFont(12, FONT_SCALE));
                    testText.setString(testLine);
                    if (testText.getLocalBounds().width > maxPathWidth && !currentLine.empty()) {
                        wrappedPath += currentLine + "\n";
                        currentLine = portName;
                    } else {
                        currentLine = testLine;
                    }
                    node = node->next;
                }
                if (!currentLine.empty()) wrappedPath += currentLine;
                routePath.setString(wrappedPath);
            }
            routePath.setPosition(rightPanelX, rightPanelY);
            window.draw(routePath);
            // Calculate height based on number of lines
            int lineCount = 1;
            for (size_t i = 0; i < pathStr.length(); i++) {
                if (pathStr[i] == '\n') lineCount++;
            }
            rightPanelY += (18 * SCALE) * lineCount + 10 * SCALE;
            
            // Route statistics - scaled font
            sf::Text routeStats;
            routeStats.setFont(font);
            routeStats.setCharacterSize(scaledFont(12, FONT_SCALE));
            routeStats.setFillColor(UITheme::TextSecondary);
            routeStats.setLineSpacing(1.3f);
            string statsStr = "Cost: $" + to_string((int)computedPath.totalCost) + "\n";
            statsStr += "Time: " + to_string((int)computedPath.totalTime) + "h\n";
            if (computedPath.totalLayoverCharges > 0) {
                statsStr += "Layover: $" + to_string((int)computedPath.totalLayoverCharges);
            }
            routeStats.setString(statsStr);
            routeStats.setPosition(WIDTH - RIGHT_PANEL_WIDTH + 10, rightPanelY);
            window.draw(routeStats);
            rightPanelY += 45;
            
            // Route Quality Score Badge
            RouteQualityScore quality = calculateRouteQuality(computedPath);
            
            // Quality badge background
            sf::RectangleShape qualityBadge(sf::Vector2f(RIGHT_PANEL_WIDTH - 25, 35));
            qualityBadge.setPosition(WIDTH - RIGHT_PANEL_WIDTH + 10, rightPanelY);
            
            // Color based on grade
            sf::Color badgeColor;
            if (quality.overallScore >= 80) badgeColor = sf::Color(20, 80, 50, 200); // Green
            else if (quality.overallScore >= 60) badgeColor = sf::Color(80, 70, 20, 200); // Yellow
            else badgeColor = sf::Color(80, 30, 30, 200); // Red
            qualityBadge.setFillColor(badgeColor);
            qualityBadge.setOutlineThickness(1);
            qualityBadge.setOutlineColor(UITheme::MaritimeTeal);
            window.draw(qualityBadge);
            
            // Grade letter
            sf::Text gradeText;
            gradeText.setFont(font);
            gradeText.setCharacterSize(18);
            gradeText.setStyle(sf::Text::Bold);
            gradeText.setFillColor(UITheme::ArcticWhite);
            gradeText.setString(quality.grade);
            gradeText.setPosition(WIDTH - RIGHT_PANEL_WIDTH + 18, rightPanelY + 5);
            window.draw(gradeText);
            
            // Quality score breakdown
            sf::Text qualityText;
            qualityText.setFont(font);
            qualityText.setCharacterSize(8);
            qualityText.setFillColor(UITheme::TextSecondary);
            string qualityStr = "Quality: " + to_string((int)quality.overallScore) + "/100";
            qualityStr += "  C:" + to_string((int)quality.costScore);
            qualityStr += " T:" + to_string((int)quality.timeScore);
            qualityStr += " R:" + to_string((int)quality.reliabilityScore);
            qualityText.setString(qualityStr);
            qualityText.setPosition(WIDTH - RIGHT_PANEL_WIDTH + 50, rightPanelY + 10);
            window.draw(qualityText);
            
            rightPanelY += 45;
            
            // Voyage Details Section - adjusted
            sf::Text voyageTitle;
            voyageTitle.setFont(font);
            voyageTitle.setCharacterSize(13);
            voyageTitle.setFillColor(UITheme::MaritimeTeal);
            voyageTitle.setString("VOYAGE DETAILS");
            voyageTitle.setPosition(WIDTH - RIGHT_PANEL_WIDTH + 10, rightPanelY);
            window.draw(voyageTitle);
            rightPanelY += 25;
            
            // Draw voyage legs
            LinkedListNode<string>* pathNode = computedPath.path.getHead();
            LinkedListNode<Edge>* edgeNode = computedPath.edges.getHead();
            LinkedListNode<double>* layoverNode = computedPath.layoverTimes.getHead();
            int legNum = 1;
            
            while (pathNode && pathNode->next && edgeNode) {
                sf::Text legText;
                legText.setFont(font);
                legText.setCharacterSize(9);
                legText.setFillColor(UITheme::TextPrimary);
                legText.setLineSpacing(1.2f);
                
                string legStr = "Leg " + to_string(legNum) + ": " + pathNode->data + " → " + pathNode->next->data + "\n";
                legStr += edgeNode->data.company + "\n";
                // Calculate duration manually
                int depMin = edgeNode->data.depart.toMinutes();
                int arrMin = edgeNode->data.arrive.toMinutes();
                if (arrMin < depMin) arrMin += 24 * 60;
                int durationHours = (arrMin - depMin) / 60;
                legStr += "$" + to_string((int)edgeNode->data.cost) + " | " + to_string(durationHours) + "h";
                
                if (layoverNode && layoverNode->data > 0) {
                    legStr += "\nLayover: " + to_string((int)layoverNode->data) + "h";
                }
                
                legText.setString(legStr);
                legText.setPosition(WIDTH - RIGHT_PANEL_WIDTH + 10, rightPanelY);
                window.draw(legText);
                rightPanelY += 65;
                
                pathNode = pathNode->next;
                edgeNode = edgeNode->next;
                if (layoverNode) layoverNode = layoverNode->next;
                legNum++;
            }

            if (showDockingPanel && dockingTimeline.getSize() > 0) {
                sf::Text dockTitle;
                dockTitle.setFont(font);
                dockTitle.setCharacterSize(scaledFont(15, FONT_SCALE));
                dockTitle.setFillColor(UITheme::MaritimeTeal);
                dockTitle.setString("DOCKING GANTT CHART");
                dockTitle.setPosition(rightPanelX, rightPanelY);
                window.draw(dockTitle);
                rightPanelY += 25 * SCALE;
                
                // Calculate time range for Gantt chart scaling
                double minTime = 999999, maxTime = 0;
                for (int i = 0; i < dockingTimeline.getSize(); i++) {
                    double arrivalHrs = dateTimeToHours(dockingTimeline[i].arrival);
                    double endHrs = dateTimeToHours(dockingTimeline[i].serviceEnd);
                    if (arrivalHrs < minTime) minTime = arrivalHrs;
                    if (endHrs > maxTime) maxTime = endHrs;
                }
                double timeRange = maxTime - minTime;
                if (timeRange < 1.0) timeRange = 24.0; // Minimum 24 hour range
                
                // Gantt chart dimensions
                float ganttX = WIDTH - RIGHT_PANEL_WIDTH + 10;
                float ganttWidth = RIGHT_PANEL_WIDTH - 25;
                float barHeight = 18;
                float rowHeight = 38;
                
                // Draw legend
                sf::RectangleShape waitLegend(sf::Vector2f(12, 10));
                waitLegend.setPosition(ganttX, rightPanelY);
                waitLegend.setFillColor(sf::Color(255, 140, 0, 200)); // Orange - waiting
                window.draw(waitLegend);
                
                sf::Text waitLabel;
                waitLabel.setFont(font);
                waitLabel.setCharacterSize(8);
                waitLabel.setFillColor(UITheme::TextSecondary);
                waitLabel.setString("Wait");
                waitLabel.setPosition(ganttX + 15, rightPanelY - 1);
                window.draw(waitLabel);
                
                sf::RectangleShape serviceLegend(sf::Vector2f(12, 10));
                serviceLegend.setPosition(ganttX + 50, rightPanelY);
                serviceLegend.setFillColor(sf::Color(0, 200, 150, 200)); // Teal - service
                window.draw(serviceLegend);
                
                sf::Text serviceLabel;
                serviceLabel.setFont(font);
                serviceLabel.setCharacterSize(8);
                serviceLabel.setFillColor(UITheme::TextSecondary);
                serviceLabel.setString("Service");
                serviceLabel.setPosition(ganttX + 65, rightPanelY - 1);
                window.draw(serviceLabel);
                
                rightPanelY += 16;
                
                // Draw time axis
                sf::RectangleShape timeAxis(sf::Vector2f(ganttWidth, 1));
                timeAxis.setPosition(ganttX, rightPanelY + 8);
                timeAxis.setFillColor(sf::Color(100, 120, 140, 150));
                window.draw(timeAxis);
                
                // Time markers
                for (int t = 0; t <= 4; t++) {
                    float markerX = ganttX + (ganttWidth * t / 4.0f);
                    sf::RectangleShape tick(sf::Vector2f(1, 5));
                    tick.setPosition(markerX, rightPanelY + 5);
                    tick.setFillColor(sf::Color(100, 120, 140, 150));
                    window.draw(tick);
                    
                    sf::Text timeLabel;
                    timeLabel.setFont(font);
                    timeLabel.setCharacterSize(7);
                    timeLabel.setFillColor(UITheme::TextMuted);
                    int hours = (int)(timeRange * t / 4.0);
                    timeLabel.setString("+" + to_string(hours) + "h");
                    timeLabel.setPosition(markerX - 8, rightPanelY + 10);
                    window.draw(timeLabel);
                }
                rightPanelY += 22;

                int eventsToShow = dockingTimeline.getSize() > 6 ? 6 : dockingTimeline.getSize();
                for (int i = 0; i < eventsToShow; i++) {
                    DockingEvent evt = dockingTimeline[i];
                    
                    // Port name label
                    sf::Text portLabel;
                    portLabel.setFont(font);
                    portLabel.setCharacterSize(8);
                    portLabel.setFillColor(UITheme::TextPrimary);
                    // Truncate port name if too long
                    string portName = evt.port;
                    if (portName.length() > 10) portName = portName.substr(0, 8) + "..";
                    portLabel.setString(portName);
                    portLabel.setPosition(ganttX, rightPanelY);
                    window.draw(portLabel);
                    
                    // Calculate bar positions
                    double arrivalHrs = dateTimeToHours(evt.arrival);
                    double serviceStartHrs = dateTimeToHours(evt.serviceStart);
                    double serviceEndHrs = dateTimeToHours(evt.serviceEnd);
                    
                    float startX = ganttX + ((arrivalHrs - minTime) / timeRange) * ganttWidth;
                    float waitEndX = ganttX + ((serviceStartHrs - minTime) / timeRange) * ganttWidth;
                    float serviceEndX = ganttX + ((serviceEndHrs - minTime) / timeRange) * ganttWidth;
                    
                    // Ensure minimum bar width for visibility
                    float minBarWidth = 4.0f;
                    float barY = rightPanelY + 12;
                    
                    // Draw waiting period bar (orange)
                    if (evt.waitHours > 0.01) {
                        float waitWidth = max(waitEndX - startX, minBarWidth);
                        sf::RectangleShape waitBar(sf::Vector2f(waitWidth, barHeight));
                        waitBar.setPosition(startX, barY);
                        waitBar.setFillColor(sf::Color(255, 140, 0, 200)); // Orange
                        waitBar.setOutlineThickness(1);
                        waitBar.setOutlineColor(sf::Color(200, 100, 0, 255));
                        window.draw(waitBar);
                        
                        // Wait time label inside bar if wide enough
                        if (waitWidth > 25) {
                            sf::Text waitText;
                            waitText.setFont(font);
                            waitText.setCharacterSize(7);
                            waitText.setFillColor(sf::Color::White);
                            waitText.setString(to_string((int)evt.waitHours) + "h");
                            waitText.setPosition(startX + 3, barY + 4);
                            window.draw(waitText);
                        }
                    }
                    
                    // Draw service period bar (teal/green)
                    double serviceHours = serviceEndHrs - serviceStartHrs;
                    if (serviceHours > 0.01) {
                        float serviceWidth = max(serviceEndX - waitEndX, minBarWidth);
                        sf::RectangleShape serviceBar(sf::Vector2f(serviceWidth, barHeight));
                        serviceBar.setPosition(waitEndX, barY);
                        serviceBar.setFillColor(sf::Color(0, 200, 150, 200)); // Teal
                        serviceBar.setOutlineThickness(1);
                        serviceBar.setOutlineColor(sf::Color(0, 150, 100, 255));
                        window.draw(serviceBar);
                        
                        // Service time label inside bar if wide enough
                        if (serviceWidth > 25) {
                            sf::Text svcText;
                            svcText.setFont(font);
                            svcText.setCharacterSize(7);
                            svcText.setFillColor(sf::Color::White);
                            svcText.setString(to_string((int)serviceHours) + "h");
                            svcText.setPosition(waitEndX + 3, barY + 4);
                            window.draw(svcText);
                        }
                    }
                    
                    // Draw arrival marker (small triangle)
                    sf::ConvexShape arrivalMarker;
                    arrivalMarker.setPointCount(3);
                    arrivalMarker.setPoint(0, sf::Vector2f(startX, barY - 4));
                    arrivalMarker.setPoint(1, sf::Vector2f(startX - 4, barY - 10));
                    arrivalMarker.setPoint(2, sf::Vector2f(startX + 4, barY - 10));
                    arrivalMarker.setFillColor(UITheme::PortGold);
                    window.draw(arrivalMarker);
                    
                    rightPanelY += rowHeight;
                }
                
                // Summary section
                rightPanelY += 5;
                sf::RectangleShape summaryDivider(sf::Vector2f(ganttWidth, 1));
                summaryDivider.setPosition(ganttX, rightPanelY);
                summaryDivider.setFillColor(sf::Color(100, 120, 140, 100));
                window.draw(summaryDivider);
                rightPanelY += 8;
                
                // Calculate totals
                double totalWait = 0, totalService = 0;
                for (int i = 0; i < dockingTimeline.getSize(); i++) {
                    totalWait += dockingTimeline[i].waitHours;
                    double svcHrs = dateTimeToHours(dockingTimeline[i].serviceEnd) - 
                                   dateTimeToHours(dockingTimeline[i].serviceStart);
                    if (svcHrs > 0) totalService += svcHrs;
                }
                
                sf::Text summaryText;
                summaryText.setFont(font);
                summaryText.setCharacterSize(9);
                summaryText.setFillColor(UITheme::TextPrimary);
                summaryText.setString("Total Wait: " + to_string((int)totalWait) + "h | Service: " + to_string((int)totalService) + "h");
                summaryText.setPosition(ganttX, rightPanelY);
                window.draw(summaryText);
                rightPanelY += 15;
            }
        } else {
            sf::Text noRouteText;
            noRouteText.setFont(font);
            noRouteText.setCharacterSize(10);
            noRouteText.setFillColor(UITheme::TextMuted);
            noRouteText.setLineSpacing(1.3f);
            noRouteText.setString("No route computed.\nSelect origin and\ndestination ports\nto find a route.");
            noRouteText.setPosition(WIDTH - RIGHT_PANEL_WIDTH + 10, rightPanelY);
            window.draw(noRouteText);
        }
        
        // ==================== BOTTOM STATUS BAR ====================
        sf::RectangleShape bottomBar(sf::Vector2f((float)WIDTH, (float)BOTTOM_BAR_HEIGHT));
        bottomBar.setPosition(0, (float)(HEIGHT - BOTTOM_BAR_HEIGHT));
        bottomBar.setFillColor(UITheme::PanelBackground);
        window.draw(bottomBar);
        
        sf::Text statusText;
        statusText.setFont(font);
        statusText.setCharacterSize(scaledFont(11, FONT_SCALE));
        statusText.setFillColor(UITheme::TextSecondary);
        
        // Build comprehensive status string
        string statusStr = "Ready | Ports: " + to_string(allPorts.getSize());
        
        // Show algorithm mode
        if (useBidirectional) {
            statusStr += " | Algo: Bidirectional";
        } else if (useDijkstra) {
            statusStr += " | Algo: Dijkstra (Cost)";
        } else {
            statusStr += " | Algo: A* (Time)";
        }
        
        // Show filter status
        if (useSubgraph && !companyFilter.empty()) {
            statusStr += " | Filter: " + companyFilter;
        }
        if (filterByWeather) {
            statusStr += " | Weather-Safe";
        }
        if (filterByCargo) {
            statusStr += " | Cargo-Check";
        }
        
        // Show route status
        if (!computedPath.path.isEmpty()) {
            statusStr += " | Route: $" + to_string((int)computedPath.totalCost) + " / " + to_string((int)computedPath.totalTime) + "h";
        }
        
        // Show simulation status
        if (shipSim.isActive) {
            statusStr += " | SIM: " + string(shipSim.isPaused ? "PAUSED" : "RUNNING");
        }
        
        statusText.setString(statusStr);
        sf::FloatRect statusBounds = statusText.getLocalBounds();
        statusText.setPosition(10, HEIGHT - BOTTOM_BAR_HEIGHT + (BOTTOM_BAR_HEIGHT - statusBounds.height) / 2);
        window.draw(statusText);

        // Draw Route Result Modal Popup
        if (showRouteResult) {
            // Semi-transparent overlay background
            sf::RectangleShape overlay(sf::Vector2f(WIDTH, HEIGHT));
            overlay.setPosition(0, 0);
            overlay.setFillColor(sf::Color(0, 0, 0, 220));
            window.draw(overlay);
            
            // Modal panel - centered
            float panelWidth = 480;
            float panelHeight = routeResult.isError ? 280 : 420;
            float panelX = (WIDTH - panelWidth) / 2;
            float panelY = (HEIGHT - panelHeight) / 2;
            
            sf::RectangleShape modalPanel(sf::Vector2f(panelWidth, panelHeight));
            modalPanel.setPosition(panelX, panelY);
            modalPanel.setFillColor(sf::Color(15, 30, 55, 250));
            modalPanel.setOutlineThickness(3);
            modalPanel.setOutlineColor(routeResult.isError ? UITheme::WarningRed : UITheme::SuccessGreen);
            window.draw(modalPanel);
            
            // Header bar
            sf::RectangleShape headerBar(sf::Vector2f(panelWidth, 50));
            headerBar.setPosition(panelX, panelY);
            headerBar.setFillColor(routeResult.isError ? sf::Color(80, 30, 30, 255) : sf::Color(20, 60, 50, 255));
            window.draw(headerBar);
            
            // Title
            sf::Text titleText;
            titleText.setFont(font);
            titleText.setCharacterSize(18);
            titleText.setStyle(sf::Text::Bold);
            titleText.setFillColor(UITheme::ArcticWhite);
            titleText.setString(routeResult.isError ? "Route Not Found" : "Route Found!");
            sf::FloatRect titleBounds = titleText.getLocalBounds();
            titleText.setPosition(panelX + 20, panelY + 14);
            window.draw(titleText);
            
            // Close button (X)
            float closeBtnX = panelX + panelWidth - 45;
            float closeBtnY = panelY + 10;
            float closeBtnSize = 30;
            
            sf::RectangleShape closeBtn(sf::Vector2f(closeBtnSize, closeBtnSize));
            closeBtn.setPosition(closeBtnX, closeBtnY);
            closeBtn.setFillColor(sf::Color(60, 60, 70, 200));
            closeBtn.setOutlineThickness(1);
            closeBtn.setOutlineColor(sf::Color(100, 100, 110));
            
            // Check if mouse is hovering close button
            sf::Vector2i mousePos = sf::Mouse::getPosition(window);
            bool hoverClose = mousePos.x >= closeBtnX && mousePos.x <= closeBtnX + closeBtnSize &&
                              mousePos.y >= closeBtnY && mousePos.y <= closeBtnY + closeBtnSize;
            if (hoverClose) {
                closeBtn.setFillColor(UITheme::WarningRed);
            }
            window.draw(closeBtn);
            
            sf::Text closeX;
            closeX.setFont(font);
            closeX.setCharacterSize(18);
            closeX.setFillColor(UITheme::ArcticWhite);
            closeX.setString("X");
            closeX.setPosition(closeBtnX + 9, closeBtnY + 3);
            window.draw(closeX);
            
            // Handle close button click
            if (hoverClose && sf::Mouse::isButtonPressed(sf::Mouse::Left)) {
                showRouteResult = false;
            }
            
            float contentY = panelY + 65;
            
            if (routeResult.isError) {
                // Error content
                sf::Text errorIcon;
                errorIcon.setFont(font);
                errorIcon.setCharacterSize(40);
                errorIcon.setFillColor(UITheme::WarningRed);
                errorIcon.setString("!");
                errorIcon.setPosition(panelX + panelWidth/2 - 10, contentY);
                window.draw(errorIcon);
                
                contentY += 60;
                
                sf::Text errorText;
                errorText.setFont(font);
                errorText.setCharacterSize(12);
                errorText.setFillColor(UITheme::TextPrimary);
                errorText.setLineSpacing(1.5f);
                errorText.setString(routeResult.errorMessage);
                errorText.setPosition(panelX + 30, contentY);
                window.draw(errorText);
            } else {
                // Success content - Route details
                
                // Route info section
                sf::Text routeLabel;
                routeLabel.setFont(font);
                routeLabel.setCharacterSize(11);
                routeLabel.setFillColor(UITheme::TextSecondary);
                routeLabel.setString("ROUTE");
                routeLabel.setPosition(panelX + 25, contentY);
                window.draw(routeLabel);
                
                sf::Text routeValue;
                routeValue.setFont(font);
                routeValue.setCharacterSize(14);
                routeValue.setFillColor(UITheme::ArcticWhite);
                routeValue.setString(routeResult.origin + "  -->  " + routeResult.destination);
                routeValue.setPosition(panelX + 25, contentY + 18);
                window.draw(routeValue);
                
                contentY += 55;
                
                // Date & Algorithm
                sf::Text dateLabel;
                dateLabel.setFont(font);
                dateLabel.setCharacterSize(10);
                dateLabel.setFillColor(UITheme::TextSecondary);
                dateLabel.setString("Date: " + routeResult.dateStr + "   |   Algorithm: " + routeResult.algorithm);
                dateLabel.setPosition(panelX + 25, contentY);
                window.draw(dateLabel);
                
                contentY += 30;
                
                // Divider line
                sf::RectangleShape divider(sf::Vector2f(panelWidth - 50, 1));
                divider.setPosition(panelX + 25, contentY);
                divider.setFillColor(sf::Color(60, 80, 100));
                window.draw(divider);
                
                contentY += 15;
                
                // Stats boxes
                float boxWidth = (panelWidth - 70) / 3;
                float boxHeight = 60;
                
                // Cost box
                sf::RectangleShape costBox(sf::Vector2f(boxWidth, boxHeight));
                costBox.setPosition(panelX + 25, contentY);
                costBox.setFillColor(sf::Color(25, 45, 70));
                costBox.setOutlineThickness(1);
                costBox.setOutlineColor(UITheme::MaritimeTeal);
                window.draw(costBox);
                
                sf::Text costLabel;
                costLabel.setFont(font);
                costLabel.setCharacterSize(9);
                costLabel.setFillColor(UITheme::TextSecondary);
                costLabel.setString("TOTAL COST");
                costLabel.setPosition(panelX + 35, contentY + 8);
                window.draw(costLabel);
                
                sf::Text costValue;
                costValue.setFont(font);
                costValue.setCharacterSize(16);
                costValue.setStyle(sf::Text::Bold);
                costValue.setFillColor(UITheme::PortGold);
                costValue.setString("$" + to_string((int)routeResult.totalCost));
                costValue.setPosition(panelX + 35, contentY + 28);
                window.draw(costValue);
                
                // Time box
                sf::RectangleShape timeBox(sf::Vector2f(boxWidth, boxHeight));
                timeBox.setPosition(panelX + 35 + boxWidth, contentY);
                timeBox.setFillColor(sf::Color(25, 45, 70));
                timeBox.setOutlineThickness(1);
                timeBox.setOutlineColor(UITheme::MaritimeTeal);
                window.draw(timeBox);
                
                sf::Text timeLabel;
                timeLabel.setFont(font);
                timeLabel.setCharacterSize(9);
                timeLabel.setFillColor(UITheme::TextSecondary);
                timeLabel.setString("DURATION");
                timeLabel.setPosition(panelX + 45 + boxWidth, contentY + 8);
                window.draw(timeLabel);
                
                sf::Text timeValue;
                timeValue.setFont(font);
                timeValue.setCharacterSize(16);
                timeValue.setStyle(sf::Text::Bold);
                timeValue.setFillColor(UITheme::SuccessGreen);
                int hours = (int)routeResult.totalTime;
                int days = hours / 24;
                int remainingHours = hours % 24;
                string timeStr = (days > 0 ? to_string(days) + "d " : "") + to_string(remainingHours) + "h";
                timeValue.setString(timeStr);
                timeValue.setPosition(panelX + 45 + boxWidth, contentY + 28);
                window.draw(timeValue);
                
                // Ports box
                sf::RectangleShape portsBox(sf::Vector2f(boxWidth, boxHeight));
                portsBox.setPosition(panelX + 45 + boxWidth * 2, contentY);
                portsBox.setFillColor(sf::Color(25, 45, 70));
                portsBox.setOutlineThickness(1);
                portsBox.setOutlineColor(UITheme::MaritimeTeal);
                window.draw(portsBox);
                
                sf::Text portsLabel;
                portsLabel.setFont(font);
                portsLabel.setCharacterSize(9);
                portsLabel.setFillColor(UITheme::TextSecondary);
                portsLabel.setString("STOPS");
                portsLabel.setPosition(panelX + 55 + boxWidth * 2, contentY + 8);
                window.draw(portsLabel);
                
                sf::Text portsValue;
                portsValue.setFont(font);
                portsValue.setCharacterSize(16);
                portsValue.setStyle(sf::Text::Bold);
                portsValue.setFillColor(UITheme::CoralOrange);
                portsValue.setString(to_string(routeResult.portCount) + " ports");
                portsValue.setPosition(panelX + 55 + boxWidth * 2, contentY + 28);
                window.draw(portsValue);
                
                contentY += boxHeight + 20;
                
                // Path visualization
                sf::Text pathLabel;
                pathLabel.setFont(font);
                pathLabel.setCharacterSize(10);
                pathLabel.setFillColor(UITheme::TextSecondary);
                pathLabel.setString("PATH:");
                pathLabel.setPosition(panelX + 25, contentY);
                window.draw(pathLabel);
                
                contentY += 18;
                
                // Draw path as chain
                string pathStr = "";
                for (int i = 0; i < routeResult.pathPorts.getSize(); i++) {
                    pathStr += routeResult.pathPorts[i];
                    if (i < routeResult.pathPorts.getSize() - 1) {
                        pathStr += " -> ";
                    }
                    // Line break every 4 ports
                    if ((i + 1) % 4 == 0 && i < routeResult.pathPorts.getSize() - 1) {
                        pathStr += "\n";
                    }
                }
                
                sf::Text pathText;
                pathText.setFont(font);
                pathText.setCharacterSize(11);
                pathText.setFillColor(UITheme::ArcticWhite);
                pathText.setLineSpacing(1.4f);
                pathText.setString(pathStr);
                pathText.setPosition(panelX + 25, contentY);
                window.draw(pathText);
                
                contentY += 55;
                
                // Layover charges if any
                if (routeResult.layoverCharges > 0) {
                    sf::Text layoverText;
                    layoverText.setFont(font);
                    layoverText.setCharacterSize(10);
                    layoverText.setFillColor(UITheme::TextSecondary);
                    layoverText.setString("(Includes $" + to_string((int)routeResult.layoverCharges) + " in layover/port charges)");
                    layoverText.setPosition(panelX + 25, contentY);
                    window.draw(layoverText);
                }
            }
            
            // Bottom instruction
            sf::Text bottomHint;
            bottomHint.setFont(font);
            bottomHint.setCharacterSize(9);
            bottomHint.setFillColor(UITheme::TextMuted);
            bottomHint.setString("Press [ESC] or click X to close");
            sf::FloatRect hintBounds = bottomHint.getLocalBounds();
            bottomHint.setPosition(panelX + (panelWidth - hintBounds.width) / 2, panelY + panelHeight - 25);
            window.draw(bottomHint);
        }
        
        // Draw Dijkstra algorithm info overlay - Similar to help overlay
        if (showDijkstraInfo && !computedPath.path.isEmpty()) {
            // Semi-transparent overlay background
            sf::RectangleShape overlay(sf::Vector2f(WIDTH, HEIGHT));
            overlay.setPosition(0, 0);
            overlay.setFillColor(sf::Color(0, 0, 0, 180));
            window.draw(overlay);
            
            // Info panel - centered and sized for 1080x720
            float panelWidth = 550;
            float panelHeight = 500;
            sf::RectangleShape infoPanel(sf::Vector2f(panelWidth, panelHeight));
            infoPanel.setPosition((WIDTH - panelWidth) / 2, (HEIGHT - panelHeight) / 2);
            infoPanel.setFillColor(UITheme::PanelBackground);
            infoPanel.setOutlineThickness(2);
            infoPanel.setOutlineColor(UITheme::SuccessGreen);
            window.draw(infoPanel);

            // Title - centered
            sf::Text infoTitle;
            infoTitle.setFont(font);
            infoTitle.setCharacterSize(16);
            infoTitle.setFillColor(UITheme::SuccessGreen);
            infoTitle.setString("Dijkstra's Algorithm - Path Finding Details");
            sf::FloatRect titleBounds = infoTitle.getLocalBounds();
            infoTitle.setPosition((WIDTH - titleBounds.width) / 2, (HEIGHT - panelHeight) / 2 + 15);
            window.draw(infoTitle);

            // Algorithm info content
            sf::Text infoText;
            infoText.setFont(font);
            infoText.setCharacterSize(10);
            infoText.setFillColor(UITheme::TextPrimary);
            infoText.setLineSpacing(1.3f);

            string infoStr = "\n\nALGORITHM: Dijkstra's Shortest Path\n";
            infoStr += "Objective: Minimize total route cost\n\n";
            
            infoStr += "ROUTE FOUND:\n";
            infoStr += "Origin: " + selectedOrigin + "\n";
            infoStr += "Destination: " + selectedDestination + "\n";
            infoStr += "Date: " + selectedDate.toString() + "\n\n";
            
            // Path details
            LinkedListNode<string>* pathNode = computedPath.path.getHead();
            int pathLength = 0;
            while (pathNode) {
                pathLength++;
                pathNode = pathNode->next;
            }
            infoStr += "PATH LENGTH: " + to_string(pathLength) + " ports\n";
            infoStr += "TOTAL COST: $" + to_string((int)computedPath.totalCost) + "\n";
            infoStr += "TOTAL TIME: " + to_string((int)computedPath.totalTime) + " hours\n";
            if (computedPath.totalLayoverCharges > 0) {
                infoStr += "LAYOVER CHARGES: $" + to_string((int)computedPath.totalLayoverCharges) + "\n";
            }
            infoStr += "\n";
            
            // Show visited nodes count
            infoStr += "NODES VISITED: " + to_string(visitedNodes.getSize()) + "\n";
            infoStr += "(Shown in gold on map)\n\n";
            
            // Show path
            infoStr += "OPTIMAL PATH:\n";
            pathNode = computedPath.path.getHead();
            LinkedListNode<Edge>* edgeNode = computedPath.edges.getHead();
            int legNum = 1;
            while (pathNode && pathNode->next && edgeNode) {
                infoStr += "Leg " + to_string(legNum) + ": " + pathNode->data + " → " + pathNode->next->data + "\n";
                infoStr += "  Company: " + edgeNode->data.company + "\n";
                infoStr += "  Cost: $" + to_string((int)edgeNode->data.cost) + "\n";
                infoStr += "  Date: " + edgeNode->data.date.toString() + "\n";
                infoStr += "  Departure: " + edgeNode->data.depart.toString() + "\n";
                infoStr += "  Arrival: " + edgeNode->data.arrive.toString() + "\n\n";
                
                pathNode = pathNode->next;
                edgeNode = edgeNode->next;
                legNum++;
                if (legNum > 10) { // Limit display
                    infoStr += "... (more legs)\n";
                    break;
                }
            }
            
            infoStr += "\nHOW DIJKSTRA WORKS:\n";
            infoStr += "1. Start at origin with cost = 0\n";
            infoStr += "2. Visit unvisited neighbors\n";
            infoStr += "3. Update costs if shorter path found\n";
            infoStr += "4. Select node with minimum cost\n";
            infoStr += "5. Repeat until destination reached\n";
            infoStr += "6. Reconstruct path from destination\n\n";
            infoStr += "Press [I] to close";

            infoText.setString(infoStr);
            sf::FloatRect textBounds = infoText.getLocalBounds();
            infoText.setPosition((WIDTH - panelWidth) / 2 + 20, (HEIGHT - panelHeight) / 2 + 45);
            window.draw(infoText);
        }

        // Draw help overlay - Enhanced with new theme and proper alignment for 1080x720
        if (showHelp) {
            // Semi-transparent overlay background
            sf::RectangleShape overlay(sf::Vector2f((float)WIDTH, (float)HEIGHT));
            overlay.setPosition(0, 0);
            overlay.setFillColor(sf::Color(0, 0, 0, 180));
            window.draw(overlay);
            
            // Help panel - centered and scaled for fullscreen
            float panelWidth = 550 * SCALE;
            float panelHeight = 520 * SCALE;
            sf::RectangleShape helpPanel(sf::Vector2f(panelWidth, panelHeight));
            helpPanel.setPosition((WIDTH - panelWidth) / 2, (HEIGHT - panelHeight) / 2);
            helpPanel.setFillColor(UITheme::PanelBackground);
            helpPanel.setOutlineThickness(2);
            helpPanel.setOutlineColor(UITheme::MaritimeTeal);
            window.draw(helpPanel);

            // Help title - centered and scaled
            sf::Text helpTitle;
            helpTitle.setFont(font);
            helpTitle.setCharacterSize(scaledFont(20, FONT_SCALE));
            helpTitle.setFillColor(UITheme::MaritimeTeal);
            helpTitle.setString("OceanRoute Nav - Help");
            sf::FloatRect titleBounds = helpTitle.getLocalBounds();
            helpTitle.setPosition((WIDTH - titleBounds.width) / 2, (HEIGHT - panelHeight) / 2 + 20 * SCALE);
            window.draw(helpTitle);

            // Help content - scaled font
            sf::Text helpText;
            helpText.setFont(font);
            helpText.setCharacterSize(scaledFont(12, FONT_SCALE));
            helpText.setFillColor(UITheme::TextPrimary);
            helpText.setLineSpacing(1.4f);

            string helpStr = "\n\nUSAGE:\n";
            helpStr += "Left-click port: Select ORIGIN (Green)/DESTINATION (Red)\n";
            helpStr += "Right-click port: AVOID/UN-AVOID port (shows X marker)\n";
            helpStr += "[D] Dijkstra | [A] A* | [2] Bidirectional | [B] Book route\n";
            helpStr += "[C] Clear selection | [E] Export route details\n\n";
            helpStr += "VISUAL FILTERING:\n";
            helpStr += "[W] Weather filter - dangerous routes fade/dashed\n";
            helpStr += "[+/-] Adjust max weather risk (1-5)\n";
            helpStr += "[F] Company filter - non-company routes faded\n";
            helpStr += "[P] Toggle port avoidance (or right-click ports)\n";
            helpStr += "Filtered elements appear FADED on map\n\n";
            helpStr += "VISUALIZATION:\n";
            helpStr += "[L] Weather legend | [T] Algorithm trace\n";
            helpStr += "[I] Show Dijkstra details | [, .] Step trace\n\n";
            helpStr += "SHIP SIMULATION:\n";
            helpStr += "[S] Start/Pause | [X] Stop | [[] []] Speed\n\n";
            helpStr += "DISPLAY:\n";
            helpStr += "[F11] Fullscreen | [ESC] Exit/Close popups\n\n";
            helpStr += "DATA STRUCTURES:\n";
            helpStr += "Graph | LinkedList | Queue | PriorityQueue | HashMap\n\n";
            helpStr += "Press [H] to toggle help";

            helpText.setString(helpStr);
            helpText.setPosition((WIDTH - panelWidth) / 2 + 25 * SCALE, (HEIGHT - panelHeight) / 2 + 55 * SCALE);
            window.draw(helpText);
        }

        // Update error popup state
        errorPopup.update();

        // Draw error popup (scaled for fullscreen)
        if (errorPopup.isVisible) {
            float popupWidth = 420 * SCALE;
            float popupHeight = 200 * SCALE;
            float popupX = (WIDTH - popupWidth) / 2;
            float popupY = TOP_BAR_HEIGHT + 80;
            
            // Shadow
            sf::RectangleShape shadow(sf::Vector2f(popupWidth + 4, popupHeight + 4));
            shadow.setPosition(popupX + 2, popupY + 2);
            shadow.setFillColor(sf::Color(0, 0, 0, 150));
            window.draw(shadow);
            
            // Popup background
            sf::RectangleShape popupBg(sf::Vector2f(popupWidth, popupHeight));
            popupBg.setPosition(popupX, popupY);
            popupBg.setFillColor(sf::Color(80, 30, 30, 245));
            popupBg.setOutlineThickness(3);
            popupBg.setOutlineColor(UITheme::WarningRed);
            window.draw(popupBg);
            
            // Error icon (scaled)
            float iconRadius = 28 * SCALE;
            sf::CircleShape errorIcon(iconRadius);
            errorIcon.setPosition(popupX + 25 * SCALE, popupY + 25 * SCALE);
            errorIcon.setFillColor(UITheme::WarningRed);
            errorIcon.setOutlineThickness(3);
            errorIcon.setOutlineColor(UITheme::ArcticWhite);
            window.draw(errorIcon);
            
            sf::Text iconText;
            iconText.setFont(font);
            iconText.setCharacterSize(scaledFont(32, FONT_SCALE));
            iconText.setFillColor(UITheme::ArcticWhite);
            iconText.setStyle(sf::Text::Bold);
            iconText.setString("!");
            sf::FloatRect iconBounds = iconText.getLocalBounds();
            iconText.setPosition(popupX + 25 * SCALE + iconRadius - iconBounds.width / 2, popupY + 28 * SCALE);
            window.draw(iconText);
            
            // Error title (scaled)
            sf::Text titleText;
            titleText.setFont(font);
            titleText.setCharacterSize(scaledFont(16, FONT_SCALE));
            titleText.setStyle(sf::Text::Bold);
            titleText.setFillColor(UITheme::ArcticWhite);
            titleText.setString(errorPopup.errorTitle);
            titleText.setPosition(popupX + 90 * SCALE, popupY + 30 * SCALE);
            window.draw(titleText);
            
            // Error message (scaled)
            sf::Text messageText;
            messageText.setFont(font);
            messageText.setCharacterSize(scaledFont(13, FONT_SCALE));
            messageText.setFillColor(UITheme::ArcticWhite);
            messageText.setLineSpacing(1.4f);
            messageText.setString(errorPopup.errorMessage);
            messageText.setPosition(popupX + 25 * SCALE, popupY + 75 * SCALE);
            window.draw(messageText);
            
            // Close instruction (scaled)
            int remainingSeconds = (int)(errorPopup.displayDuration - errorPopup.displayTimer.getElapsedTime().asSeconds());
            if (remainingSeconds < 0) remainingSeconds = 0;
            sf::Text closeText;
            closeText.setFont(font);
            closeText.setCharacterSize(scaledFont(11, FONT_SCALE));
            closeText.setFillColor(UITheme::TextSecondary);
            closeText.setString("Auto-closes in " + to_string(remainingSeconds) + "s | Click anywhere to dismiss");
            sf::FloatRect closeBounds = closeText.getLocalBounds();
            closeText.setPosition(popupX + (popupWidth - closeBounds.width) / 2, popupY + popupHeight - 30 * SCALE);
            window.draw(closeText);
            
            // Allow manual dismiss on click
            if (mousePressed && errorPopup.isVisible) {
                if (mousePos.x >= popupX && mousePos.x <= popupX + popupWidth &&
                    mousePos.y >= popupY && mousePos.y <= popupY + popupHeight) {
                    errorPopup.hide();
                }
            }
        }

        window.display();
    }

    return 0;
}
