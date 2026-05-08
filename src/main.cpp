#include <iostream>

import neuron;

void game() {}

int main() {
    neuron::InstanceOptions options{};
    // options.initial_validation_message_blacklist.insert(601872502);
    return neuron::run<game>(options);
}
