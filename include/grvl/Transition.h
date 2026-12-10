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

#ifndef GRVL_TRANSITION_H_
#define GRVL_TRANSITION_H_

#include <grvl/Event.h>

#include <stdint.h>

namespace grvl {

    /// A value that changes gradually from its current one to a target over
    /// some time, e.g. the opacity of a fading component or the value shown
    /// by a progress bar.
    ///
    /// The value is computed from the time whenever it is read. Running
    /// transitions are kept in a shared list: the Manager ends the ones that
    /// are over on every main loop iteration (UpdateAll()), triggering their
    /// end events, and keeps drawing frames while any is running
    /// (AnyRunning()).
    class Transition {
    public:
        /// Maps the progress of a transition in time (0.0 - 1.0) to the
        /// progress of its value (0.0 at the start, 1.0 at the end).
        using Easing = float (*)(float progress);

        /// Starts and ends slowly.
        static float EaseInOut(float progress);
        /// Starts fast and ends slowly, so that a transition replaced while
        /// running carries on smoothly.
        static float EaseOut(float progress);

        explicit Transition(float value = 0.0f, Easing easing = EaseInOut);

        /// A copy gets the current value, without the transition in progress.
        Transition(const Transition& other);
        Transition& operator=(const Transition& other);

        ~Transition();

        /// Sets the value at once, stopping the transition in progress (its
        /// end event isn't triggered).
        void Set(float value);

        /// @return Value at this time.
        float Get() const;

        /// @return Value at the end of the transition in progress, or the
        /// value if there is none.
        float GetTarget() const;

        /// Changes the value gradually from its current one to the given one,
        /// replacing the transition in progress.
        ///
        /// @param target Value at the end.
        /// @param milliseconds Duration, with 0 the value is set at the next
        ///                     UpdateAll() (after the delay).
        /// @param onEnd Event triggered once the transition is over (not when
        ///              it is replaced or stopped with Set()).
        /// @param delay Time in milliseconds before the transition starts,
        ///              the value stays as it is until then.
        /// @param sender Sender of the end event.
        void To(float target, uint32_t milliseconds, const Event& onEnd = {}, uint32_t delay = 0, void* sender = nullptr);

        bool IsRunning() const { return running; }

        /// Ends the transitions that are over, triggering their end events,
        /// called by the Manager on every main loop iteration.
        static void UpdateAll();

        /// @return Whether there is any transition in progress, i.e. whether
        /// the next frames will be different.
        static bool AnyRunning();

    private:
        void Stop();

        Easing easing;
        // the value, or with a transition in progress: the value at its start
        float value;
        float target { 0.0f };
        uint64_t start { 0 };
        uint32_t duration { 0 };
        bool running { false };
        Event onEnd {};
    };

} /* namespace grvl */

#endif /* GRVL_TRANSITION_H_ */
