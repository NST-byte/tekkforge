#include <juce_core/juce_core.h>

#include <iostream>

// Fuehrt alle registrierten juce::UnitTests aus. Exit-Code 1, wenn irgendwas fehlschlaegt.
int main()
{
    juce::UnitTestRunner runner;
    runner.setAssertOnFailure (false);
    runner.runAllTests();

    int failures = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
        if (const auto* r = runner.getResult (i))
            failures += r->failures;

    std::cout << (failures == 0 ? "ALLE TESTS OK" : "TESTS FEHLGESCHLAGEN: " + std::to_string (failures)) << std::endl;
    return failures == 0 ? 0 : 1;
}
