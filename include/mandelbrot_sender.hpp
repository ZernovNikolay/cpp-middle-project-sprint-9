#pragma once
#include "types.hpp"
#include <complex>
#include <stdexec/execution.hpp>
#include <vector>

template <typename Receiver>
struct MandelbrotOperationState {
    Receiver receiver_;
    mandelbrot::ViewPort viewport_;
    RenderSettings settings_;
    PixelRegion region_;

    void start() noexcept {
        // Вычисляем размеры региона
        uint32_t region_width = region_.end_col - region_.start_col;
        uint32_t region_height = region_.end_row - region_.start_row;

        PixelMatrix matrix;
        matrix.reserve(region_height);

        for (uint32_t y = region_.start_row; y < region_.end_row; ++y) {
            // Создаем новую строку для текущего Y
            std::vector<uint32_t> row;
            row.reserve(region_width);

            for (uint32_t x = region_.start_col; x < region_.end_col; ++x) {
                // Преобразование экранных координат в комплексную плоскость
                double cr =
                    viewport_.x_min + (static_cast<double>(x) * (viewport_.x_max - viewport_.x_min) / settings_.width);
                double ci =
                    viewport_.y_min + (static_cast<double>(y) * (viewport_.y_max - viewport_.y_min) / settings_.height);

                std::complex<double> c(cr, ci);
                std::complex<double> z(0, 0);
                uint32_t iter = 0;

                while (std::norm(z) <= settings_.escape_radius * settings_.escape_radius &&
                       iter < settings_.max_iterations) {
                    z = z * z + c;
                    iter++;
                }
                row.push_back(iter);
            }

            matrix.push_back(std::move(row));
        }

        stdexec::set_value(std::move(receiver_), std::move(matrix));
    }
};

struct MandelbrotSender {
    using is_sender = void;
    mandelbrot::ViewPort viewport_;
    RenderSettings settings_;
    PixelRegion region_;

    template <typename Env>
    auto get_completion_signatures(Env &&) const noexcept
        -> stdexec::completion_signatures<stdexec::set_value_t(PixelMatrix)> {
        return {};
    }

    template <stdexec::receiver Receiver>
    auto connect(Receiver rcvr) const {
        return MandelbrotOperationState<Receiver>{std::move(rcvr), viewport_, settings_, region_};
    }
};

inline auto MakeMandelbrotSender(mandelbrot::ViewPort viewport, RenderSettings settings, PixelRegion region) {
    return MandelbrotSender{viewport, settings, region};
}