#pragma once
#include "mandelbrot_sender.hpp"
#include "types.hpp"
#include <algorithm>
#include <exec/static_thread_pool.hpp>
#include <stdexec/execution.hpp>
#include <utility>
#include <vector>

class MandelbrotRenderer {
private:
    exec::static_thread_pool thread_pool_;

public:
    explicit MandelbrotRenderer(std::uint32_t num_threads = std::thread::hardware_concurrency())
        : thread_pool_{num_threads} {}

    template <size_t N>
    [[nodiscard]] auto RenderAsync(mandelbrot::ViewPort viewport, RenderSettings settings) {
        uint32_t stripe_height = settings.height / N;

        auto create_stripe_sender = [&](size_t i) {
            uint32_t start_row = static_cast<uint32_t>(i * stripe_height);
            uint32_t end_row = (i == N - 1) ? settings.height : start_row + stripe_height;

            PixelRegion region{.start_row = start_row, .end_row = end_row, .start_col = 0, .end_col = settings.width};

            return stdexec::on(thread_pool_.get_scheduler(), MakeMandelbrotSender(viewport, settings, region)) |
                   stdexec::then([settings, region](PixelMatrix matrix) {
                       ColorMatrix colors;
                       colors.reserve(matrix.size());

                       for (const auto &row : matrix) {
                           std::vector<mandelbrot::RgbColor> color_row;
                           color_row.reserve(row.size());
                           for (uint32_t it : row) {
                               uint8_t val = static_cast<uint8_t>(255 * it / settings.max_iterations);
                               color_row.push_back({val, val, val});
                           }
                           colors.push_back(std::move(color_row));
                       }
                       // Возвращаем результат полосы: {Цвета, Итерации, Регион}
                       return std::make_tuple(std::move(colors), std::move(matrix), region);
                   });
        };

        return [=]<size_t... Is>(std::index_sequence<Is...>) {
            return stdexec::when_all(create_stripe_sender(Is)...) |
                   stdexec::then([settings, viewport](auto... results) {
                       RenderResult final_res;
                       final_res.settings = settings;
                       final_res.viewport = viewport;
                       final_res.color_data.resize(settings.height);
                       final_res.pixel_data.resize(settings.height);

                       (
                           [&](auto &stripe_tuple) {
                               auto &[colors, pixels, reg] = stripe_tuple;

                               for (size_t i = 0; i < colors.size(); ++i) {
                                   uint32_t global_y = reg.start_row + static_cast<uint32_t>(i);
                                   final_res.color_data[global_y] = std::move(colors[i]);
                                   final_res.pixel_data[global_y] = std::move(pixels[i]);
                               }
                           }(results),
                           ...);

                       return final_res;
                   });
        }(std::make_index_sequence<N>{});
    }
};