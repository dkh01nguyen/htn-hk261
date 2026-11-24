#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace miot::actuators {

/**
 * Hardware-agnostic interface for controllable output devices (relays, pumps, fans).
 */
class IActuator {
public:
    virtual ~IActuator() = default;

    virtual const char* name() const = 0;
    virtual bool setState(bool on) = 0;
    virtual bool getState() const = 0;
};

/**
 * Lightweight non-owning registry mapping actuator target names to IActuator instances.
 */
class ActuatorRegistry {
public:
    bool registerActuator(IActuator* actuator) {
        if (actuator == nullptr || actuator->name() == nullptr || actuator->name()[0] == '\0') {
            return false;
        }
        if (findByName(actuator->name()) != nullptr) {
            return false;
        }
        actuators_.push_back(actuator);
        return true;
    }

    IActuator* findByName(const std::string& targetName) const {
        for (IActuator* actuator : actuators_) {
            if (actuator != nullptr && targetName == actuator->name()) {
                return actuator;
            }
        }
        return nullptr;
    }

    bool setState(const std::string& targetName, bool on) const {
        IActuator* actuator = findByName(targetName);
        if (actuator == nullptr) {
            return false;
        }
        return actuator->setState(on);
    }

    size_t count() const {
        return actuators_.size();
    }

private:
    std::vector<IActuator*> actuators_;
};

}  // namespace miot::actuators
