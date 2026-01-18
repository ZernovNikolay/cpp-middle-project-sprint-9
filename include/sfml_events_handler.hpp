#pragma once

#include "types.hpp"
#include <SFML/Graphics.hpp>
#include <stdexec/execution.hpp>

class SfmlEventHandler {
public:
    using is_sender = void;

    template <typename Receiver>
    struct OperationState {
        Receiver receiver_;
        sf::RenderWindow &window_;
        RenderSettings render_settings_;
        AppState &state_;
        sf::Clock &zoom_clock_;

        static constexpr float ZOOM_INTERVAL_MS = 100.0f;

        template <typename R>
        explicit OperationState(R &&r, sf::RenderWindow &window, RenderSettings render_settings, AppState &state,
                                sf::Clock &zoom_clock)
            : receiver_{std::forward<R>(r)}, window_{window}, render_settings_{render_settings}, state_{state},
              zoom_clock_{zoom_clock} {}

        void start() noexcept {
            HandleEvents();

            // Если после обработки событий флаг выхода true — прерываем цепочку
            if (state_.should_exit) {
                stdexec::set_stopped(std::move(receiver_));
                return;
            }

            HandleContinuousZoom();

            // Завершаем успешно, передавая управление дальше
            stdexec::set_value(std::move(receiver_));
        }

    private:
        void HandleEvents() {
            sf::Event event;
            while (window_.pollEvent(event)) {
                switch (event.type) {
                case sf::Event::Closed:
                    state_.should_exit = true;
                    window_.close();
                    break;
                case sf::Event::MouseButtonPressed:
                    if (event.mouseButton.button == sf::Mouse::Left)
                        state_.left_mouse_pressed = true;
                    if (event.mouseButton.button == sf::Mouse::Right)
                        state_.right_mouse_pressed = true;
                    break;
                case sf::Event::MouseButtonReleased:
                    if (event.mouseButton.button == sf::Mouse::Left)
                        state_.left_mouse_pressed = false;
                    if (event.mouseButton.button == sf::Mouse::Right)
                        state_.right_mouse_pressed = false;
                    break;
                default:
                    break;
                }
            }
        }

        void HandleContinuousZoom() {
            if ((state_.left_mouse_pressed || state_.right_mouse_pressed) &&
                zoom_clock_.getElapsedTime().asMilliseconds() >= ZOOM_INTERVAL_MS) {

                sf::Vector2i mouse_pos = sf::Mouse::getPosition(window_);

                if (mouse_pos.x >= 0 && mouse_pos.x < static_cast<int>(render_settings_.width) && mouse_pos.y >= 0 &&
                    mouse_pos.y < static_cast<int>(render_settings_.height)) {

                    ZoomToPoint(mouse_pos.x, mouse_pos.y, state_.left_mouse_pressed);
                    zoom_clock_.restart();
                }
            }
        }

        void ZoomToPoint(int pixel_x, int pixel_y, bool zoom_in, double factor = 0.8) {
            const double target_x = state_.viewport.x_min +
                                    (static_cast<double>(pixel_x) / render_settings_.width) * state_.viewport.width();
            const double target_y = state_.viewport.y_min +
                                    (static_cast<double>(pixel_y) / render_settings_.height) * state_.viewport.height();

            const double zoom_factor = zoom_in ? factor : (1.0 / factor);
            const double new_width = state_.viewport.width() * zoom_factor;
            const double new_height = state_.viewport.height() * zoom_factor;

            // Центрируем новый вьюпорт относительно точки курсора
            const double ratio_x = static_cast<double>(pixel_x) / render_settings_.width;
            const double ratio_y = static_cast<double>(pixel_y) / render_settings_.height;

            state_.viewport.x_min = target_x - ratio_x * new_width;
            state_.viewport.x_max = state_.viewport.x_min + new_width;
            state_.viewport.y_min = target_y - ratio_y * new_height;
            state_.viewport.y_max = state_.viewport.y_min + new_height;

            state_.need_rerender = true;
        }
    };

    SfmlEventHandler(sf::RenderWindow &window, RenderSettings render_settings, AppState &state, sf::Clock &zoom_clock)
        : window_{window}, render_settings_{render_settings}, state_{state}, zoom_clock_{zoom_clock} {}

    template <typename Env>
    auto get_completion_signatures(Env &&) const noexcept
        -> stdexec::completion_signatures<stdexec::set_value_t(), stdexec::set_stopped_t()> {
        return {};
    }

    template <stdexec::receiver Receiver>
    auto connect(Receiver rcvr) {
        return OperationState<Receiver>{std::move(rcvr), window_, render_settings_, state_, zoom_clock_};
    }

private:
    sf::RenderWindow &window_;
    RenderSettings render_settings_;
    AppState &state_;
    sf::Clock &zoom_clock_;
};