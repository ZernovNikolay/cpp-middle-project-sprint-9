#include <SFML/Graphics.hpp>
#include <exec/static_thread_pool.hpp>
#include <gtest/gtest.h>
#include <stdexec/execution.hpp>

#include "mandelbrot.hpp"
#include "mandelbrot_renderer.hpp"
#include "mandelbrot_sender.hpp"
#include "sfml_events_handler.hpp"
#include "types.hpp"

#include <optional>

// Для теста в Docker через xvfb-run !!!!!!

// Ресивер для захвата значения T
template <typename T>
struct ExpectValueReceiver {
    using is_receiver = void;
    std::optional<T> &value_store;
    bool &called;

    void set_value(T val) noexcept {
        value_store = std::move(val);
        called = true;
    }
    void set_error(auto &&) noexcept { ADD_FAILURE() << "set_error called unexpectedly"; }
    void set_stopped() noexcept { ADD_FAILURE() << "set_stopped called unexpectedly"; }
};

// Ресивер для void-сендеров
struct ExpectVoidReceiver {
    using is_receiver = void;
    bool &called;
    bool &stopped;

    void set_value() noexcept { called = true; }
    void set_error(auto &&) noexcept { ADD_FAILURE() << "set_error called unexpectedly"; }
    void set_stopped() noexcept { stopped = true; }
};

// 1. Тест MandelbrotSender
TEST(MandelbrotSenderTest, CorrectSubRegionCalculation) {
    RenderSettings settings{.width = 100, .height = 100, .max_iterations = 100, .escape_radius = 2.0};
    mandelbrot::ViewPort viewport{-2.0, 1.0, -1.0, 1.0};
    PixelRegion region{0, 20, 0, 100};  // Тестируем первые 20 строк

    auto sender = MakeMandelbrotSender(viewport, settings, region);

    std::optional<PixelMatrix> result;
    bool called = false;
    auto op = stdexec::connect(sender, ExpectValueReceiver<PixelMatrix>{result, called});
    stdexec::start(op);

    ASSERT_TRUE(called);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->size(), 20);        // Проверка высоты региона
    EXPECT_EQ((*result)[0].size(), 100);  // Проверка ширины
    // Проверка, что значение итерации для точки (0,0) - вне множества Мандельброта (должно быть мало)
    EXPECT_LT((*result)[0][0], settings.max_iterations);
}

// 2. Тест MandelbrotRenderer
TEST(MandelbrotRendererTest, ParallelRenderingMergeSuccess) {
    MandelbrotRenderer renderer(4);
    RenderSettings settings{.width = 40, .height = 40, .max_iterations = 50, .escape_radius = 2.0};
    mandelbrot::ViewPort viewport{-2.0, 1.0, -1.0, 1.0};

    // Рендерим асинхронно, разбивая на 4 полосы
    auto sender = renderer.RenderAsync<4>(viewport, settings);

    // Используем sync_wait для получения результата
    auto result_opt = stdexec::sync_wait(sender);

    ASSERT_TRUE(result_opt.has_value());
    auto &render_res = std::get<0>(*result_opt);

    EXPECT_EQ(render_res.color_data.size(), 40);
    EXPECT_EQ(render_res.pixel_data.size(), 40);
    EXPECT_EQ(render_res.color_data[0].size(), 40);
}

// 3. Тест CalculateMandelbrotAsyncSender (логика флага перерисовки)
TEST(CalculateAsyncSenderTest, RerenderLogic) {
    MandelbrotRenderer renderer(1);
    AppState state;
    RenderSettings settings{.width = 100, .height = 100, .max_iterations = 10};

    state.viewport = {-2, 1, -1, 1};

    // Сценарий А: need_rerender = false
    state.need_rerender = false;
    CalculateMandelbrotAsyncSender sender_skip(state, settings, renderer);
    auto res_skip = stdexec::sync_wait(sender_skip);
    // Должен вернуть пустой результат (мы установили width/height в 0 в реализации)
    EXPECT_EQ(std::get<0>(*res_skip).color_data.size(), 0);

    // Сценарий Б: need_rerender = true
    state.need_rerender = true;
    CalculateMandelbrotAsyncSender sender_run(state, settings, renderer);
    auto res_run = stdexec::sync_wait(sender_run);
    // Должен отрендерить 100 строк и сбросить флаг
    EXPECT_EQ(std::get<0>(*res_run).color_data.size(), 100);
    EXPECT_FALSE(state.need_rerender);
}

// 4. Тест SfmlEventHandler
TEST(SfmlEventHandlerTest, EmitsStoppedOnExitFlag) {
    sf::RenderWindow window;
    AppState state;
    RenderSettings settings;
    sf::Clock clock;

    state.should_exit = true;

    SfmlEventHandler handler(window, settings, state, clock);

    bool called = false;
    bool stopped = false;
    auto op = stdexec::connect(handler, ExpectVoidReceiver{called, stopped});
    stdexec::start(op);

    EXPECT_FALSE(called);
    EXPECT_TRUE(stopped);  // Должен сработать set_stopped
}

// 5. Интеграционный тест всего пайплайна (один шаг)
TEST(MandelbrotIntegrationTest, PipelineExecutionFlow) {
    sf::RenderWindow window;
    AppState state;
    state.need_rerender = true;  // Сразу просим рендер
    RenderSettings settings{.width = 30, .height = 30, .max_iterations = 20};
    MandelbrotRenderer renderer(2);
    sf::Clock clock;

    // Собираем пайплайн, как в main.cpp
    auto pipeline = SfmlEventHandler{window, settings, state, clock} |
                    stdexec::let_value([&]() { return CalculateMandelbrotAsyncSender{state, settings, renderer}; });

    // Выполняем один проход
    auto result_opt = stdexec::sync_wait(pipeline);

    ASSERT_TRUE(result_opt.has_value());
    auto &final_res = std::get<0>(*result_opt);

    // Проверяем, что данные прошли через всю цепочку
    EXPECT_EQ(final_res.color_data.size(), 30);
    EXPECT_EQ(final_res.settings.width, 30);
    EXPECT_FALSE(state.need_rerender);  // Флаг был обработан и сброшен
}