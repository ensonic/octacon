// logic for handling dual wiper pots

#ifndef EndlessPotentiometer_h
#define EndlessPotentiometer_h

class EndlessPotentiometer {
public:
    EndlessPotentiometer();

    float update(float va, float vb);

    // ignore changes less than this in the 0.0 ... 1.0 range
    float threshold = 0;
private:
    float lastVa = 0.0f;
    float lastVb = 0.0f;
    bool useA = false;
    bool initialized = false;
};

#endif // EndlessPotentiometer_h
