#pragma once

#include "mandelbrot_renderer.hpp"
#include <stdexec/execution.hpp>

class CalculateMandelbrotAsyncSender {
public:
    using is_sender = void;

    explicit CalculateMandelbrotAsyncSender(AppState &state, RenderSettings render_settings,
                                            MandelbrotRenderer &renderer)
        : state_(state), render_settings_{render_settings}, renderer_{renderer} {}

    template <typename Env>
    auto get_completion_signatures(Env &&) const noexcept
        -> stdexec::completion_signatures<stdexec::set_value_t(RenderResult)> {
        return {};
    }

    template <stdexec::receiver Receiver>
    auto connect(Receiver rcvr) const {
        RenderSettings effective_settings = render_settings_;

        if (state_.need_rerender) {
            state_.need_rerender = false;
        } else {
            effective_settings.width = 0;
            effective_settings.height = 0;
        }

        return stdexec::connect(renderer_.RenderAsync<THREAD_POOL_SIZE>(state_.viewport, effective_settings),
                                std::move(rcvr));
    }

private:
    RenderSettings render_settings_;
    MandelbrotRenderer &renderer_;
    AppState &state_;
};