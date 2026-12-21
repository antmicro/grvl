#ifndef POSIXAPP_H_
#define POSIXAPP_H_

#include <atomic>

#include <grvl/platform/Application.h>

namespace grvl {

    class PosixApp : public Application {
    public:
        // The effective Num Lock state
        virtual bool IsNumLockEnabled() const = 0;

    protected:
        PosixApp(int width, int height, bool rotate_sideways);

        void SetCallbacks(gui_callbacks_t& callbacks) override;

        static uint64_t CurrentTimestamp();

    private:
        std::atomic<uint64_t> last_user_activity_ms { 0 };
    };
}

#endif // POSIXAPP_H_
