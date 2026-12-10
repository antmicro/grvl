// Copyright 2014-2024 Antmicro <antmicro.com>
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// SPDX-License-Identifier: Apache-2.0

#include <grvl/Manager.h>
#include <grvl/Transition.h>
#include <grvl/grvl.h>

#include <algorithm>
#include <vector>

namespace grvl {

    // Transitions in progress. Never freed, so that transitions destroyed at
    // exit can still remove themselves.
    static std::vector<Transition*>& RunningTransitions()
    {
        static auto* transitions = new std::vector<Transition*>();
        return *transitions;
    }

    static uint64_t Now()
    {
        return grvl::Callbacks()->get_timestamp();
    }

    float Transition::EaseInOut(float progress)
    {
        return progress * progress * (3.0f - 2.0f * progress);
    }

    float Transition::EaseOut(float progress)
    {
        const float remaining = 1.0f - progress;
        return 1.0f - remaining * remaining * remaining;
    }

    Transition::Transition(float value, Easing easing)
        : easing(easing)
        , value(value)
    {
    }

    Transition::Transition(const Transition& other)
        : easing(other.easing)
        , value(other.Get())
    {
    }

    Transition& Transition::operator=(const Transition& other)
    {
        if(this != &other) {
            easing = other.easing;
            Set(other.Get());
        }
        return *this;
    }

    Transition::~Transition()
    {
        Stop();
    }

    void Transition::Stop()
    {
        if(!running) {
            return;
        }
        running = false;
        auto& transitions = RunningTransitions();
        transitions.erase(std::remove(transitions.begin(), transitions.end(), this), transitions.end());
    }

    void Transition::Set(float newValue)
    {
        Stop();
        value = newValue;
    }

    float Transition::Get() const
    {
        if(!running) {
            return value;
        }

        const uint64_t now = Now();
        if(now < start) {
            return value; // delayed, not started yet
        }
        const uint64_t elapsed = now - start;
        if(elapsed >= duration) {
            return target;
        }

        return value + (target - value) * easing(static_cast<float>(elapsed) / duration);
    }

    float Transition::GetTarget() const
    {
        return running ? target : value;
    }

    void Transition::To(float newTarget, uint32_t milliseconds, const Event& onEndEvent, uint32_t delay, void* sender)
    {
        // start from wherever a transition in progress got to
        Set(Get());

        target = newTarget;
        start = Now() + delay;
        duration = milliseconds;
        onEnd = onEndEvent;
        onEnd.SetSenderPointer(sender);

        // even a transition with no duration ends in UpdateAll(), so that the
        // end event is always triggered the same way
        running = true;
        RunningTransitions().push_back(this);
    }

    void Transition::UpdateAll()
    {
        const uint64_t now = Now();
        // copied, as ending a transition can start another one
        const std::vector<Transition*> transitions = RunningTransitions();

        for(Transition* transition : transitions) {
            if(!transition->running || now < transition->start + transition->duration) {
                continue;
            }
            transition->Set(transition->target);
            if(transition->onEnd.IsSet()) {
                Manager::GetInstance().GetEventsQueueInstance().push(&transition->onEnd);
            }
        }
    }

    bool Transition::AnyRunning()
    {
        return !RunningTransitions().empty();
    }

} /* namespace grvl */
