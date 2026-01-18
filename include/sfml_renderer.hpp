#pragma once

#include "types.hpp"
#include <SFML/Graphics.hpp>
#include <stdexec/execution.hpp>

class SFMLRender {
public:
    using is_sender = void;

    template <typename Receiver>
    struct OperationState {
        Receiver receiver_;
        RenderResult render_result_;
        sf::Image &image_;
        sf::Texture &texture_;
        sf::Sprite &sprite_;
        sf::RenderWindow &window_;
        RenderSettings render_settings_;

        void start() noexcept {
            // обновляем изображение
            if (!render_result_.color_data.empty()) {
                for (unsigned int y = 0; y < render_settings_.height; ++y) {
                    //
                    if (y < render_result_.color_data.size()) {
                        for (unsigned int x = 0; x < render_settings_.width; ++x) {
                            if (x < render_result_.color_data[y].size()) {
                                const auto &rgb = render_result_.color_data[y][x];
                                sf::Color sf_color(rgb.r, rgb.g, rgb.b);

                                image_.setPixel(x, y, sf_color);
                            }
                        }
                    }
                }
                texture_.loadFromImage(image_);
                sprite_.setTexture(texture_);
            }

            window_.clear();
            window_.draw(sprite_);
            window_.display();

            stdexec::set_value(std::move(receiver_));
        }
    };

    RenderResult render_result_;
    sf::Image &image_;
    sf::Texture &texture_;
    sf::Sprite &sprite_;
    sf::RenderWindow &window_;
    RenderSettings render_settings_;

    SFMLRender(RenderResult render_result, sf::Image &image, sf::Texture &texture, sf::Sprite &sprite,
               sf::RenderWindow &window, RenderSettings render_settings)
        : render_result_(std::move(render_result)), image_{image}, texture_{texture}, sprite_{sprite}, window_{window},
          render_settings_{render_settings} {}

    template <typename Env>
    auto get_completion_signatures(Env &&) const noexcept -> stdexec::completion_signatures<stdexec::set_value_t()>;

    template <stdexec::receiver Receiver>
    auto connect(Receiver receiver) && {
        return OperationState<Receiver>{
            std::move(receiver), std::move(render_result_), image_, texture_, sprite_, window_, render_settings_};
    }
};