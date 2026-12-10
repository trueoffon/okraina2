#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>
#include <algorithm>

OkrainaAudioProcessor::OkrainaAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    delayBufferL.resize (maxDelaySamples, 0.0);
    delayBufferR.resize (maxDelaySamples, 0.0);
    for (int i = 0; i < scopeSize; ++i)
    {
        scopeL[i].store (0.0f);
        scopeR[i].store (0.0f);
    }
    buildPresets();
    applyPreset (0);
}

juce::AudioProcessorValueTreeState::ParameterLayout OkrainaAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterFloat> ("macro", "Сдвиг каналов // Макро-Хаас", 0.0f, 1.0f, 0.75f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("headShadow", "Тень головы", 0.0f, 1.0f, 0.35f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("attack", "Атака (Транзиенты)", 0.0f, 1.0f, 0.50f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("concrete", "Бетонный колодец", 0.0f, 1.0f, 0.30f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("resonance", "Резонанс", 0.0f, 1.0f, 0.25f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("tape", "Лента", 0.0f, 1.0f, 0.35f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("drift", "Дрифт", 0.0f, 1.0f, 0.25f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("sat", "Промзона / Сатурация", 0.0f, 1.0f, 0.30f));

    params.push_back (std::make_unique<juce::AudioParameterBool> ("phaseR", "Фаза R", false));
    params.push_back (std::make_unique<juce::AudioParameterBool> ("mono", "Моно", false));
    params.push_back (std::make_unique<juce::AudioParameterBool> ("delta", "Дельта", false));
    params.push_back (std::make_unique<juce::AudioParameterBool> ("clipper", "Клиппер", true));

    params.push_back (std::make_unique<juce::AudioParameterChoice> ("seqMode", "Режим секвенсора",
        juce::StringArray { "Вперёд", "Назад", "Маятник", "Хаос" }, 0));
    params.push_back (std::make_unique<juce::AudioParameterChoice> ("rateIdx", "Скорость шагов",
        juce::StringArray { "1/32", "1/16", "1/8", "1/4", "1/2", "1/1" }, 2));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("swing", "Свинг", 0.0f, 0.75f, 0.0f));

    for (int i = 0; i < 6; ++i)
    {
        juce::String idx = juce::String (i + 1);
        params.push_back (std::make_unique<juce::AudioParameterChoice> ("stepChan" + idx, "Шаг " + idx + " Канал",
            juce::StringArray { "L", "R", "ВЫКЛ" }, (i == 1 || i == 5) ? 1 : 0));
        params.push_back (std::make_unique<juce::AudioParameterFloat> ("stepMs" + idx, "Шаг " + idx + " Задержка (мс)",
            juce::NormalisableRange<float> (0.0f, 35.0f, 0.05f, 0.6f), (i == 1) ? 2.8f : ((i == 5) ? 2.0f : 1.0f)));
    }

    return { params.begin(), params.end() };
}

void OkrainaAudioProcessor::buildPresets()
{
    presets.clear();
    auto add = [&] (const char* cat, const char* nm, float m, float hs, float att, float conc, float res, float tp, float dr, float st, int sm, int rt, float sw,
                    std::array<int, 6> ch, std::array<float, 6> ms)
    {
        PresetData p;
        p.category = juce::String::fromUTF8 (cat);
        p.name = juce::String::fromUTF8 (nm);
        p.macro = m; p.headShadow = hs; p.attack = att; p.concrete = conc;
        p.resonance = res; p.tape = tp; p.drift = dr; p.sat = st;
        p.seqMode = sm; p.rateIdx = rt; p.swing = sw;
        p.stepChan = ch; p.stepMs = ms;
        presets.push_back (p);
    };

    // 1. ВИЧ-ХАУС (1-12)
    add ("ВИЧ-ХАУС", "01. Ржавый Хаас v7.0",      0.75f, 0.35f, 0.50f, 0.30f, 0.25f, 0.35f, 0.25f, 0.30f, 0, 2, 0.00f, {0,1,0,0,0,1}, {1.0f,2.8f,0.5f,0.5f,1.0f,2.0f});
    add ("ВИЧ-ХАУС", "02. Холодный Кристалл",     0.65f, 0.20f, 0.70f, 0.15f, 0.15f, 0.10f, 0.10f, 0.10f, 0, 2, 0.00f, {0,1,0,1,0,1}, {0.8f,1.4f,2.2f,1.1f,0.9f,1.8f});
    add ("ВИЧ-ХАУС", "03. Бетонная Окраина",      0.82f, 0.45f, 0.40f, 0.72f, 0.30f, 0.40f, 0.30f, 0.45f, 2, 3, 0.15f, {0,0,1,1,0,1}, {3.5f,5.2f,4.1f,6.8f,2.5f,7.5f});
    add ("ВИЧ-ХАУС", "04. Ржавый Трансформатор",  0.80f, 0.50f, 0.35f, 0.40f, 0.45f, 0.55f, 0.35f, 0.78f, 0, 2, 0.10f, {1,0,1,0,1,0}, {2.0f,4.5f,1.5f,3.8f,2.4f,5.0f});
    add ("ВИЧ-ХАУС", "05. Кассетный Дрейф",       0.70f, 0.40f, 0.45f, 0.25f, 0.20f, 0.80f, 0.75f, 0.35f, 2, 3, 0.20f, {0,1,0,1,0,1}, {1.5f,2.5f,3.2f,2.1f,1.8f,3.5f});
    add ("ВИЧ-ХАУС", "06. Полночный Сдвиг",       0.88f, 0.60f, 0.55f, 0.55f, 0.25f, 0.50f, 0.40f, 0.40f, 1, 3, 0.00f, {0,1,1,0,0,1}, {4.0f,8.0f,12.0f,6.0f,9.5f,14.0f});
    add ("ВИЧ-ХАУС", "07. Цепной Резонанс",       0.78f, 0.30f, 0.60f, 0.35f, 0.75f, 0.30f, 0.20f, 0.55f, 0, 1, 0.00f, {0,1,0,1,0,1}, {6.5f,9.2f,7.8f,11.0f,5.4f,8.6f});
    add ("ВИЧ-ХАУС", "08. Сквозняк в Подъезде",   0.72f, 0.35f, 0.65f, 0.45f, 0.20f, 0.25f, 0.30f, 0.25f, 3, 1, 0.25f, {0,1,0,1,0,1}, {1.2f,3.4f,0.8f,4.2f,1.6f,2.9f});
    add ("ВИЧ-ХАУС", "09. Туман над Промзоной",   0.85f, 0.65f, 0.25f, 0.68f, 0.30f, 0.60f, 0.50f, 0.35f, 2, 4, 0.00f, {0,0,1,1,0,1}, {5.0f,7.5f,10.0f,12.5f,8.0f,6.0f});
    add ("ВИЧ-ХАУС", "10. Сплит-Фокус",           0.68f, 0.25f, 0.80f, 0.15f, 0.15f, 0.20f, 0.15f, 0.20f, 0, 2, 0.00f, {0,1,0,1,0,1}, {0.6f,1.2f,0.6f,1.8f,0.9f,1.5f});
    add ("ВИЧ-ХАУС", "11. Гул ЛЭП",               0.76f, 0.55f, 0.45f, 0.35f, 0.50f, 0.45f, 0.40f, 0.65f, 0, 2, 0.12f, {1,1,0,0,1,0}, {2.2f,3.1f,1.9f,4.0f,2.7f,3.6f});
    add ("ВИЧ-ХАУС", "12. Предел Штурвала",       0.98f, 0.50f, 0.50f, 0.60f, 0.55f, 0.60f, 0.45f, 0.85f, 3, 1, 0.18f, {0,1,0,1,0,1}, {8.0f,16.0f,12.0f,22.0f,10.0f,26.0f});

    // 2. БАС (13-22)
    add ("БАС", "13. Суб-Фундамент",              0.42f, 0.20f, 0.85f, 0.10f, 0.10f, 0.25f, 0.05f, 0.35f, 0, 2, 0.00f, {0,1,0,1,0,1}, {0.4f,0.6f,0.5f,0.7f,0.4f,0.6f});
    add ("БАС", "14. Ржавый 808",                 0.50f, 0.30f, 0.80f, 0.15f, 0.20f, 0.40f, 0.10f, 0.68f, 0, 2, 0.00f, {0,1,0,1,0,1}, {0.5f,0.8f,0.6f,0.9f,0.5f,0.8f});
    add ("БАС", "15. Глухой Толчок",              0.38f, 0.25f, 0.92f, 0.08f, 0.10f, 0.20f, 0.05f, 0.30f, 0, 3, 0.00f, {0,0,1,1,0,1}, {0.3f,0.4f,0.5f,0.6f,0.3f,0.5f});
    add ("БАС", "16. Тёмный Рис-Бас",             0.68f, 0.40f, 0.60f, 0.25f, 0.30f, 0.55f, 0.35f, 0.55f, 2, 3, 0.10f, {0,1,0,1,0,1}, {1.2f,2.1f,1.6f,2.8f,1.4f,2.4f});
    add ("БАС", "17. Сварной Шов",                0.55f, 0.35f, 0.75f, 0.18f, 0.25f, 0.45f, 0.15f, 0.60f, 0, 2, 0.00f, {0,1,0,1,0,1}, {0.7f,1.1f,0.8f,1.3f,0.7f,1.0f});
    add ("БАС", "18. Плёночный Низ",              0.45f, 0.30f, 0.80f, 0.12f, 0.12f, 0.70f, 0.20f, 0.42f, 0, 3, 0.00f, {0,1,0,1,0,1}, {0.5f,0.7f,0.6f,0.8f,0.5f,0.7f});
    add ("БАС", "19. Узкий Моно-Бас",             0.28f, 0.15f, 0.90f, 0.05f, 0.05f, 0.25f, 0.05f, 0.35f, 0, 2, 0.00f, {0,1,0,1,0,1}, {0.2f,0.3f,0.2f,0.4f,0.2f,0.3f});
    add ("БАС", "20. Вибрация Трубы",             0.62f, 0.45f, 0.70f, 0.30f, 0.52f, 0.35f, 0.20f, 0.50f, 0, 2, 0.08f, {1,0,1,0,1,0}, {1.0f,1.8f,1.3f,2.2f,1.1f,1.9f});
    add ("БАС", "21. Перегруз Цеха",              0.58f, 0.35f, 0.78f, 0.20f, 0.35f, 0.45f, 0.15f, 0.85f, 0, 1, 0.00f, {0,1,0,1,0,1}, {0.6f,1.0f,0.8f,1.2f,0.7f,1.1f});
    add ("БАС", "22. Тихий Гуд",                  0.40f, 0.30f, 0.82f, 0.15f, 0.15f, 0.30f, 0.10f, 0.25f, 0, 4, 0.00f, {0,1,0,1,0,1}, {0.4f,0.6f,0.5f,0.7f,0.4f,0.6f});

    // 3. УДАРНЫЕ (23-32)
    add ("УДАРНЫЕ", "23. Снэп-Хэт",               0.62f, 0.15f, 0.95f, 0.12f, 0.15f, 0.15f, 0.15f, 0.20f, 0, 1, 0.22f, {0,1,0,1,0,1}, {0.4f,0.9f,0.5f,1.3f,0.6f,1.1f});
    add ("УДАРНЫЕ", "24. Рваный Снейр",           0.70f, 0.30f, 0.88f, 0.38f, 0.25f, 0.35f, 0.15f, 0.48f, 0, 2, 0.00f, {0,1,0,1,0,1}, {1.2f,2.4f,1.5f,3.0f,1.4f,2.6f});
    add ("УДАРНЫЕ", "25. Металлический Римшот",   0.66f, 0.20f, 0.92f, 0.28f, 0.48f, 0.20f, 0.10f, 0.40f, 0, 1, 0.15f, {1,0,1,0,1,0}, {1.8f,3.2f,2.1f,4.0f,1.9f,3.5f});
    add ("УДАРНЫЕ", "26. Ритм-Шаги 1/16",         0.74f, 0.25f, 0.85f, 0.20f, 0.20f, 0.20f, 0.15f, 0.30f, 0, 1, 0.18f, {0,1,0,1,0,1}, {0.5f,2.5f,0.8f,3.5f,1.0f,4.5f});
    add ("УДАРНЫЕ", "27. Триольный Свинг",        0.68f, 0.30f, 0.82f, 0.25f, 0.20f, 0.30f, 0.20f, 0.32f, 2, 1, 0.45f, {0,1,1,0,1,0}, {0.8f,1.9f,2.4f,1.1f,2.8f,1.4f});
    add ("УДАРНЫЕ", "28. Пробивной Кик",          0.35f, 0.15f, 0.98f, 0.10f, 0.10f, 0.25f, 0.05f, 0.38f, 0, 2, 0.00f, {0,1,0,1,0,1}, {0.2f,0.4f,0.3f,0.5f,0.2f,0.4f});
    add ("УДАРНЫЕ", "29. Перкуссионный Хаос",     0.78f, 0.35f, 0.80f, 0.35f, 0.30f, 0.25f, 0.30f, 0.35f, 3, 1, 0.20f, {0,1,0,1,0,1}, {1.0f,4.5f,2.0f,6.5f,1.5f,5.0f});
    add ("УДАРНЫЕ", "30. Сухой Клэп",             0.64f, 0.20f, 0.90f, 0.18f, 0.15f, 0.20f, 0.10f, 0.28f, 0, 2, 0.00f, {0,1,0,1,0,1}, {0.9f,1.8f,1.1f,2.2f,1.0f,1.9f});
    add ("УДАРНЫЕ", "31. Ржавый Шейкер",          0.72f, 0.30f, 0.85f, 0.22f, 0.25f, 0.45f, 0.35f, 0.52f, 0, 0, 0.28f, {0,1,0,1,0,1}, {0.6f,1.4f,0.8f,1.8f,0.7f,1.6f});
    add ("УДАРНЫЕ", "32. Конвейер Ударов",        0.70f, 0.25f, 0.88f, 0.24f, 0.20f, 0.30f, 0.15f, 0.36f, 0, 2, 0.00f, {0,0,0,1,1,1}, {1.5f,2.0f,2.5f,1.5f,2.0f,2.5f});

    // 4. ПЭДЫ (33-42)
    add ("ПЭДЫ", "33. Бесконечный Горизонт",      0.86f, 0.45f, 0.30f, 0.65f, 0.20f, 0.50f, 0.45f, 0.20f, 2, 4, 0.00f, {0,1,0,1,0,1}, {4.5f,8.5f,6.5f,11.0f,5.5f,9.5f});
    add ("ПЭДЫ", "34. Холодный Хор",              0.80f, 0.55f, 0.35f, 0.55f, 0.25f, 0.45f, 0.35f, 0.22f, 2, 3, 0.00f, {0,1,1,0,0,1}, {3.2f,6.4f,4.8f,7.6f,3.8f,6.0f});
    add ("ПЭДЫ", "35. Старая Плёнка",             0.75f, 0.50f, 0.30f, 0.40f, 0.18f, 0.88f, 0.78f, 0.38f, 0, 4, 0.10f, {0,1,0,1,0,1}, {2.5f,4.2f,3.1f,5.0f,2.8f,4.6f});
    add ("ПЭДЫ", "36. Глубокий Колодец",          0.84f, 0.48f, 0.28f, 0.82f, 0.32f, 0.40f, 0.30f, 0.28f, 1, 4, 0.00f, {0,0,1,1,0,1}, {6.0f,9.0f,12.0f,15.0f,10.0f,7.5f});
    add ("ПЭДЫ", "37. Дыхание Окраин",            0.78f, 0.42f, 0.35f, 0.50f, 0.22f, 0.60f, 0.65f, 0.30f, 2, 5, 0.00f, {0,1,0,1,0,1}, {3.0f,5.5f,4.2f,6.8f,3.6f,6.0f});
    add ("ПЭДЫ", "38. Стеклянный Шлейф",          0.82f, 0.22f, 0.45f, 0.48f, 0.18f, 0.25f, 0.25f, 0.12f, 0, 3, 0.00f, {0,1,0,1,0,1}, {2.8f,5.2f,3.9f,6.4f,3.1f,5.8f});
    add ("ПЭДЫ", "39. Тёмный Эмбиент",            0.85f, 0.68f, 0.25f, 0.70f, 0.28f, 0.65f, 0.55f, 0.40f, 2, 5, 0.00f, {1,0,1,0,1,0}, {5.2f,8.8f,7.0f,10.5f,6.2f,9.2f});
    add ("ПЭДЫ", "40. Волна Корреляции",          0.76f, 0.38f, 0.40f, 0.45f, 0.20f, 0.40f, 0.45f, 0.20f, 2, 3, 0.12f, {0,1,0,1,0,1}, {2.2f,4.4f,3.3f,5.5f,2.6f,4.8f});
    add ("ПЭДЫ", "41. Ржавый Шёпот",              0.68f, 0.45f, 0.40f, 0.42f, 0.25f, 0.55f, 0.40f, 0.46f, 0, 4, 0.00f, {0,1,0,1,0,1}, {1.8f,3.2f,2.4f,3.8f,2.0f,3.4f});
    add ("ПЭДЫ", "42. Ночной Сигнал",             0.83f, 0.52f, 0.32f, 0.62f, 0.35f, 0.58f, 0.50f, 0.35f, 1, 4, 0.00f, {0,1,1,0,1,0}, {4.0f,7.2f,5.6f,8.8f,4.8f,8.0f});

    // 5. ИНСТРУМЕНТЫ (43-52)
    add ("ИНСТРУМЕНТЫ", "43. Двойник Вокала",    0.58f, 0.30f, 0.72f, 0.20f, 0.12f, 0.35f, 0.22f, 0.22f, 0, 3, 0.00f, {0,1,0,1,0,1}, {1.4f,2.2f,1.6f,2.5f,1.5f,2.3f});
    add ("ИНСТРУМЕНТЫ", "44. Ближний Шёпот",      0.48f, 0.25f, 0.78f, 0.12f, 0.10f, 0.40f, 0.18f, 0.20f, 0, 3, 0.00f, {0,1,0,1,0,1}, {0.8f,1.3f,0.9f,1.5f,0.8f,1.4f});
    add ("ИНСТРУМЕНТЫ", "45. Сухой Дабл-Трек",    0.54f, 0.22f, 0.82f, 0.08f, 0.10f, 0.20f, 0.12f, 0.18f, 0, 2, 0.00f, {0,1,0,1,0,1}, {1.1f,1.7f,1.2f,1.9f,1.1f,1.8f});
    add ("ИНСТРУМЕНТЫ", "46. Ржавая Гитара",      0.72f, 0.38f, 0.65f, 0.32f, 0.35f, 0.45f, 0.25f, 0.65f, 0, 2, 0.08f, {0,1,0,1,0,1}, {1.6f,2.8f,2.0f,3.4f,1.8f,3.0f});
    add ("ИНСТРУМЕНТЫ", "47. Чистый Перебор",     0.64f, 0.25f, 0.75f, 0.26f, 0.15f, 0.25f, 0.18f, 0.12f, 2, 2, 0.00f, {0,1,0,1,0,1}, {1.2f,2.0f,1.5f,2.4f,1.3f,2.1f});
    add ("ИНСТРУМЕНТЫ", "48. Острый Лид",         0.74f, 0.28f, 0.78f, 0.24f, 0.28f, 0.30f, 0.20f, 0.38f, 0, 1, 0.10f, {0,1,0,1,0,1}, {1.0f,2.1f,1.3f,2.6f,1.1f,2.3f});
    add ("ИНСТРУМЕНТЫ", "49. Плёночный Синт",     0.68f, 0.36f, 0.60f, 0.28f, 0.22f, 0.68f, 0.55f, 0.34f, 2, 3, 0.12f, {0,1,0,1,0,1}, {1.5f,2.6f,1.9f,3.1f,1.7f,2.8f});
    add ("ИНСТРУМЕНТЫ", "50. Металлический Арп",  0.76f, 0.30f, 0.80f, 0.30f, 0.42f, 0.25f, 0.20f, 0.40f, 0, 1, 0.15f, {0,1,0,1,0,1}, {0.9f,2.4f,1.2f,3.2f,1.0f,2.8f});
    add ("ИНСТРУМЕНТЫ", "51. Широкий План",       0.80f, 0.52f, 0.42f, 0.54f, 0.18f, 0.35f, 0.25f, 0.20f, 0, 3, 0.00f, {0,1,0,1,0,1}, {2.6f,4.5f,3.2f,5.2f,2.8f,4.8f});
    add ("ИНСТРУМЕНТЫ", "52. Живой Дубль",        0.60f, 0.28f, 0.76f, 0.22f, 0.14f, 0.32f, 0.24f, 0.22f, 2, 2, 0.05f, {0,1,0,1,0,1}, {1.3f,2.1f,1.5f,2.4f,1.4f,2.2f});

    // 6. ПРОМЗОНА (53-60)
    add ("ПРОМЗОНА", "53. Дрон Подстанции",       0.86f, 0.60f, 0.30f, 0.68f, 0.62f, 0.55f, 0.48f, 0.72f, 2, 4, 0.00f, {1,0,1,0,1,0}, {4.5f,7.8f,6.0f,9.5f,5.2f,8.4f});
    add ("ПРОМЗОНА", "54. Дрилл-Скольжение",      0.78f, 0.32f, 0.86f, 0.26f, 0.28f, 0.30f, 0.22f, 0.48f, 3, 1, 0.32f, {0,1,0,1,0,1}, {0.8f,3.2f,1.2f,4.8f,0.9f,3.8f});
    add ("ПРОМЗОНА", "55. Дельта-Срез",           0.75f, 0.35f, 0.50f, 0.35f, 0.25f, 0.35f, 0.25f, 0.35f, 0, 2, 0.00f, {0,1,0,1,0,1}, {1.5f,3.0f,2.0f,4.0f,1.8f,3.5f});
    add ("ПРОМЗОНА", "56. Моно-Тест",             0.50f, 0.25f, 0.70f, 0.20f, 0.15f, 0.25f, 0.15f, 0.25f, 0, 2, 0.00f, {0,1,0,1,0,1}, {0.8f,1.6f,1.0f,2.0f,0.9f,1.8f});
    add ("ПРОМЗОНА", "57. Фазовый Разлом",        0.90f, 0.45f, 0.55f, 0.50f, 0.55f, 0.45f, 0.40f, 0.60f, 3, 1, 0.20f, {1,0,0,1,1,0}, {3.5f,7.0f,11.0f,5.0f,9.0f,14.0f});
    add ("ПРОМЗОНА", "58. Ржавый Сигнал",         0.82f, 0.50f, 0.50f, 0.42f, 0.48f, 0.75f, 0.65f, 0.88f, 0, 1, 0.15f, {0,1,0,1,0,1}, {2.0f,4.2f,2.8f,5.6f,2.4f,4.8f});
    add ("ПРОМЗОНА", "59. Пустой Цех",            0.84f, 0.42f, 0.40f, 0.88f, 0.38f, 0.30f, 0.25f, 0.20f, 2, 3, 0.00f, {0,1,0,1,0,1}, {5.5f,9.5f,7.5f,12.5f,6.5f,10.5f});
    add ("ПРОМЗОНА", "60. Финальный Удар",        0.92f, 0.38f, 0.85f, 0.45f, 0.35f, 0.45f, 0.30f, 0.74f, 0, 2, 0.10f, {0,1,0,1,0,1}, {1.8f,3.6f,2.4f,4.8f,2.0f,4.2f});
}

int OkrainaAudioProcessor::getNumPrograms()
{
    return (int) presets.size();
}

void OkrainaAudioProcessor::setCurrentProgram (int index)
{
    applyPreset (index);
}

const juce::String OkrainaAudioProcessor::getProgramName (int index)
{
    if (index >= 0 && index < (int) presets.size())
        return "[" + presets[index].category + "] " + presets[index].name;
    return {};
}

void OkrainaAudioProcessor::applyPreset (int index)
{
    if (presets.empty()) return;
    currentPresetIndex = juce::jlimit (0, (int) presets.size() - 1, index);
    const auto& p = presets[currentPresetIndex];

    auto setParam = [&] (const juce::String& id, float rawVal)
    {
        if (auto* param = apvts.getParameter (id))
            param->setValueNotifyingHost (param->convertTo0to1 (rawVal));
    };

    setParam ("macro", p.macro);
    setParam ("headShadow", p.headShadow);
    setParam ("attack", p.attack);
    setParam ("concrete", p.concrete);
    setParam ("resonance", p.resonance);
    setParam ("tape", p.tape);
    setParam ("drift", p.drift);
    setParam ("sat", p.sat);
    setParam ("seqMode", (float) p.seqMode);
    setParam ("rateIdx", (float) p.rateIdx);
    setParam ("swing", p.swing);

    for (int i = 0; i < 6; ++i)
    {
        juce::String idx = juce::String (i + 1);
        setParam ("stepChan" + idx, (float) p.stepChan[i]);
        setParam ("stepMs" + idx, p.stepMs[i]);
    }
}

void OkrainaAudioProcessor::triggerRandom()
{
    auto& rng = juce::Random::getSystemRandom();
    for (int i = 0; i < 6; ++i)
    {
        juce::String idx = juce::String (i + 1);
        if (auto* pc = apvts.getParameter ("stepChan" + idx))
            pc->setValueNotifyingHost (pc->convertTo0to1 ((float) rng.nextInt (2)));
        if (auto* pm = apvts.getParameter ("stepMs" + idx))
        {
            float ms = 0.4f + rng.nextFloat() * 14.0f;
            pm->setValueNotifyingHost (pm->convertTo0to1 (ms));
        }
    }
}

void OkrainaAudioProcessor::triggerMutate()
{
    auto& rng = juce::Random::getSystemRandom();
    for (int i = 0; i < 6; ++i)
    {
        juce::String idx = juce::String (i + 1);
        if (auto* pm = apvts.getParameter ("stepMs" + idx))
        {
            float cur = apvts.getRawParameterValue ("stepMs" + idx)->load();
            float delta = (rng.nextFloat() * 2.0f - 1.0f) * (cur * 0.25f + 0.35f);
            pm->setValueNotifyingHost (pm->convertTo0to1 (juce::jlimit (0.0f, 35.0f, cur + delta)));
        }
    }
}

void OkrainaAudioProcessor::swapChannels()
{
    for (int i = 0; i < 6; ++i)
    {
        juce::String idx = juce::String (i + 1);
        int cur = (int) std::round (apvts.getRawParameterValue ("stepChan" + idx)->load());
        if (cur == 0 || cur == 1)
        {
            if (auto* pc = apvts.getParameter ("stepChan" + idx))
                pc->setValueNotifyingHost (pc->convertTo0to1 ((float) (1 - cur)));
        }
    }
}

void OkrainaAudioProcessor::shiftPattern (int dir)
{
    std::array<int, 6> ch;
    std::array<float, 6> ms;
    for (int i = 0; i < 6; ++i)
    {
        juce::String idx = juce::String (i + 1);
        ch[i] = (int) std::round (apvts.getRawParameterValue ("stepChan" + idx)->load());
        ms[i] = apvts.getRawParameterValue ("stepMs" + idx)->load();
    }
    for (int i = 0; i < 6; ++i)
    {
        int src = (i - dir + 6) % 6;
        juce::String idx = juce::String (i + 1);
        if (auto* pc = apvts.getParameter ("stepChan" + idx))
            pc->setValueNotifyingHost (pc->convertTo0to1 ((float) ch[src]));
        if (auto* pm = apvts.getParameter ("stepMs" + idx))
            pm->setValueNotifyingHost (pm->convertTo0to1 (ms[src]));
    }
}

void OkrainaAudioProcessor::resetAll()
{
    applyPreset (currentPresetIndex);
    if (auto* p = apvts.getParameter ("phaseR")) p->setValueNotifyingHost (0.0f);
    if (auto* p = apvts.getParameter ("mono")) p->setValueNotifyingHost (0.0f);
    if (auto* p = apvts.getParameter ("delta")) p->setValueNotifyingHost (0.0f);
    if (auto* p = apvts.getParameter ("clipper")) p->setValueNotifyingHost (1.0f);
}

void OkrainaAudioProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    std::fill (delayBufferL.begin(), delayBufferL.end(), 0.0);
    std::fill (delayBufferR.begin(), delayBufferR.end(), 0.0);
    writeIndex = 0;
    shadowStateL = shadowStateR = 0.0;
    subStateL = subStateR = 0.0;
    dcInL = dcOutL = dcInR = dcOutR = 0.0;
    ap1L = ap2L = ap1R = ap2R = 0.0;
    envFast = envSlow = 0.0;
}

void OkrainaAudioProcessor::releaseResources() {}

bool OkrainaAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

double OkrainaAudioProcessor::readDelayHermite (const std::vector<double>& buffer, double delaySamples) const
{
    double d = juce::jlimit (1.0, (double) (maxDelaySamples - 4), delaySamples);
    double readPos = (double) writeIndex - d;
    while (readPos < 0.0) readPos += (double) maxDelaySamples;

    int i1 = (int) readPos;
    double frac = readPos - (double) i1;

    int i0 = (i1 - 1 + maxDelaySamples) % maxDelaySamples;
    int i2 = (i1 + 1) % maxDelaySamples;
    int i3 = (i1 + 2) % maxDelaySamples;

    double y0 = buffer[i0];
    double y1 = buffer[i1];
    double y2 = buffer[i2];
    double y3 = buffer[i3];

    double c0 = y1;
    double c1 = 0.5 * (y2 - y0);
    double c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3;
    double c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);

    return ((c3 * frac + c2) * frac + c1) * frac + c0;
}

void OkrainaAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0 || buffer.getNumChannels() < 2) return;

    float* chL = buffer.getWritePointer (0);
    float* chR = buffer.getWritePointer (1);

    const double targetMacro    = apvts.getRawParameterValue ("macro")->load();
    const double targetShadow   = apvts.getRawParameterValue ("headShadow")->load();
    const double targetAttack   = apvts.getRawParameterValue ("attack")->load();
    const double targetConcrete = apvts.getRawParameterValue ("concrete")->load();
    const double targetRes      = apvts.getRawParameterValue ("resonance")->load();
    const double targetTape     = apvts.getRawParameterValue ("tape")->load();
    const double targetDrift    = apvts.getRawParameterValue ("drift")->load();
    const double targetSat      = apvts.getRawParameterValue ("sat")->load();

    const bool phaseR  = apvts.getRawParameterValue ("phaseR")->load() > 0.5f;
    const bool mono    = apvts.getRawParameterValue ("mono")->load() > 0.5f;
    const bool delta   = apvts.getRawParameterValue ("delta")->load() > 0.5f;
    const bool clipper = apvts.getRawParameterValue ("clipper")->load() > 0.5f;

    const int seqMode = (int) std::round (apvts.getRawParameterValue ("seqMode")->load());
    const int rateIdx = (int) std::round (apvts.getRawParameterValue ("rateIdx")->load());
    const double swing = apvts.getRawParameterValue ("swing")->load();

    std::array<int, 6> stepCh;
    std::array<double, 6> stepDelayMs;
    for (int i = 0; i < 6; ++i)
    {
        juce::String idx = juce::String (i + 1);
        stepCh[i] = (int) std::round (apvts.getRawParameterValue ("stepChan" + idx)->load());
        stepDelayMs[i] = apvts.getRawParameterValue ("stepMs" + idx)->load();
    }

    double bpm = 128.0;
    bool isPlaying = false;
    double ppqPos = 0.0;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (pos->getBpm().hasValue()) bpm = *pos->getBpm();
            isPlaying = pos->getIsPlaying();
            if (pos->getPpqPosition().hasValue()) ppqPos = *pos->getPpqPosition();
        }
    }

    static constexpr double rateBeats[6] = { 0.125, 0.25, 0.5, 1.0, 2.0, 4.0 };
    double beatsPerStep = rateBeats[juce::jlimit (0, 5, rateIdx)];
    double stepFreqHz = (bpm / 60.0) / beatsPerStep;

    const double paramAlpha = 1.0 - std::exp (-1.0 / (0.015 * currentSampleRate));
    const double shadowCoeff = 1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * 5500.0 / currentSampleRate);
    const double subCoeff = 1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * 130.0 / currentSampleRate);

    double corrNum = 0.0, corrDenL = 1e-12, corrDenR = 1e-12;
    double rmsAcc = 0.0;
    bool guardActive = false;

    for (int n = 0; n < numSamples; ++n)
    {
        smoothMacro    += paramAlpha * (targetMacro - smoothMacro);
        smoothShadow   += paramAlpha * (targetShadow - smoothShadow);
        smoothAttack   += paramAlpha * (targetAttack - smoothAttack);
        smoothConcrete += paramAlpha * (targetConcrete - smoothConcrete);
        smoothRes      += paramAlpha * (targetRes - smoothRes);
        smoothTape     += paramAlpha * (targetTape - smoothTape);
        smoothDrift    += paramAlpha * (targetDrift - smoothDrift);
        smoothSat      += paramAlpha * (targetSat - smoothSat);

        if (isPlaying)
        {
            double rawStep = ppqPos / beatsPerStep;
            int idx = ((int) std::floor (rawStep)) % 6;
            if (idx < 0) idx += 6;
            if (seqMode == 1) idx = 5 - idx;
            else if (seqMode == 2)
            {
                int cyc = ((int) std::floor (rawStep)) % 10;
                if (cyc < 0) cyc += 10;
                idx = (cyc < 6) ? cyc : (10 - cyc);
            }
            currentStep = idx;
            ppqPos += (bpm / 60.0) / currentSampleRate;
        }
        else
        {
            double swingMod = (currentStep % 2 == 1) ? (1.0 - swing * 0.45) : (1.0 + swing * 0.45);
            phaseAcc += (stepFreqHz * swingMod) / currentSampleRate;
            if (phaseAcc >= 1.0)
            {
                phaseAcc -= 1.0;
                if (seqMode == 0) currentStep = (currentStep + 1) % 6;
                else if (seqMode == 1) currentStep = (currentStep + 5) % 6;
                else if (seqMode == 2)
                {
                    currentStep += pingPongDir;
                    if (currentStep >= 5) { currentStep = 5; pingPongDir = -1; }
                    else if (currentStep <= 0) { currentStep = 0; pingPongDir = 1; }
                }
                else
                {
                    currentStep = (currentStep + 1 + ((int) (wowPhase * 17.0) % 4)) % 6;
                }
            }
        }

        double dryL = (double) chL[n];
        double dryR = (double) chR[n];

        subStateL += subCoeff * (dryL - subStateL);
        subStateR += subCoeff * (dryR - subStateR);
        double highL = dryL - subStateL;
        double highR = dryR - subStateR;

        double peakIn = std::max (std::abs (dryL), std::abs (dryR));
        envFast += (peakIn > envFast ? 0.05 : 0.001) * (peakIn - envFast);
        envSlow += 0.0002 * (peakIn - envSlow);
        double transientMask = juce::jlimit (0.0, 1.0, (envFast - envSlow) * 6.0 * smoothAttack);

        wowPhase += 1.1 / currentSampleRate;
        if (wowPhase >= 1.0) wowPhase -= 1.0;
        flutterPhase += 6.3 / currentSampleRate;
        if (flutterPhase >= 1.0) flutterPhase -= 1.0;
        double driftMs = smoothDrift * (0.35 * std::sin (wowPhase * juce::MathConstants<double>::twoPi)
                                      + 0.12 * std::sin (flutterPhase * juce::MathConstants<double>::twoPi));

        int chMode = stepCh[currentStep];
        double baseMs = stepDelayMs[currentStep];
        double macroCurve = std::pow (smoothMacro, 1.25) * 1.45;
        double transientScale = 1.0 - transientMask * 0.65;

        double targetMsL = 0.0;
        double targetMsR = 0.0;
        if (chMode == 0)
            targetMsL = (baseMs * macroCurve * transientScale) + std::max (0.0, driftMs);
        else if (chMode == 1)
            targetMsR = (baseMs * macroCurve * transientScale) + std::max (0.0, -driftMs);

        if (smoothMacro > 0.72)
        {
            double extra = (smoothMacro - 0.72) * 2.2;
            targetMsL += extra * 0.35;
            targetMsR += extra * 0.65;
        }

        double glideAlpha = 1.0 - std::exp (-1.0 / ((0.004 + smoothTape * 0.018) * currentSampleRate));
        smoothedDelayL += glideAlpha * (targetMsL - smoothedDelayL);
        smoothedDelayR += glideAlpha * (targetMsR - smoothedDelayR);

        delayBufferL[writeIndex] = highL + subStateL * (1.0 - 0.55 * smoothMacro);
        delayBufferR[writeIndex] = highR + subStateR * (1.0 - 0.55 * smoothMacro);

        double dSampL = std::max (1.0, smoothedDelayL * 0.001 * currentSampleRate);
        double dSampR = std::max (1.0, smoothedDelayR * 0.001 * currentSampleRate);

        double wetL = readDelayHermite (delayBufferL, dSampL);
        double wetR = readDelayHermite (delayBufferR, dSampR);

        shadowStateL += shadowCoeff * (wetL - shadowStateL);
        shadowStateR += shadowCoeff * (wetR - shadowStateR);
        double shadowAmtL = smoothShadow * juce::jlimit (0.0, 1.0, smoothedDelayL / 12.0);
        double shadowAmtR = smoothShadow * juce::jlimit (0.0, 1.0, smoothedDelayR / 12.0);
        wetL = wetL * (1.0 - shadowAmtL * 0.55) + shadowStateL * (shadowAmtL * 0.55);
        wetR = wetR * (1.0 - shadowAmtR * 0.55) + shadowStateR * (shadowAmtR * 0.55);

        if (smoothConcrete > 0.01)
        {
            double erDuck = 1.0 - transientMask * 0.4;
            double erL = 0.45 * readDelayHermite (delayBufferL, 0.0067 * currentSampleRate)
                       + 0.30 * readDelayHermite (delayBufferR, 0.0137 * currentSampleRate)
                       + 0.20 * readDelayHermite (delayBufferL, 0.0231 * currentSampleRate);
            double erR = 0.45 * readDelayHermite (delayBufferR, 0.0089 * currentSampleRate)
                       + 0.30 * readDelayHermite (delayBufferL, 0.0179 * currentSampleRate)
                       + 0.20 * readDelayHermite (delayBufferR, 0.0273 * currentSampleRate);
            wetL += erL * smoothConcrete * 0.42 * erDuck;
            wetR += erR * smoothConcrete * 0.42 * erDuck;
        }

        if (smoothRes > 0.01)
        {
            double g = 0.35 * smoothRes;
            double inApL = wetL + g * ap1L;
            double outApL = -g * inApL + ap1L;
            ap1L = inApL;
            wetL = wetL * (1.0 - 0.4 * smoothRes) + outApL * (0.4 * smoothRes);

            double inApR = wetR + g * ap1R;
            double outApR = -g * inApR + ap1R;
            ap1R = inApR;
            wetR = wetR * (1.0 - 0.4 * smoothRes) + outApR * (0.4 * smoothRes);
        }

        wetL = wetL + subStateL * (0.55 * smoothMacro);
        wetR = wetR + subStateR * (0.55 * smoothMacro);

        if (smoothSat > 0.01 || smoothTape > 0.01)
        {
            double driveL = 1.0 + smoothSat * 3.8 + smoothTape * 1.2;
            double driveR = 1.0 + smoothSat * 4.1 + smoothTape * 1.15;
            double satL = std::tanh (wetL * driveL) / std::tanh (driveL);
            double satR = std::tanh (wetR * driveR) / std::tanh (driveR);
            double mixSat = juce::jlimit (0.0, 1.0, smoothSat * 0.75 + smoothTape * 0.35);
            wetL = wetL * (1.0 - mixSat) + satL * mixSat;
            wetR = wetR * (1.0 - mixSat) + satR * mixSat;
        }

        if (phaseR) wetR = -wetR;

        double prod = wetL * wetR;
        if (prod < -0.25)
        {
            guardActive = true;
            double mid = 0.5 * (wetL + wetR);
            wetL = wetL * 0.92 + mid * 0.08;
            wetR = wetR * 0.92 + mid * 0.08;
        }

        double cleanL = wetL - dcInL + 0.995 * dcOutL;
        dcInL = wetL; dcOutL = cleanL;
        double cleanR = wetR - dcInR + 0.995 * dcOutR;
        dcInR = wetR; dcOutR = cleanR;

        double outL = cleanL;
        double outR = cleanR;

        if (delta)
        {
            outL = (outL - dryL) * 1.45;
            outR = (outR - dryR) * 1.45;
        }

        if (mono)
        {
            double m = 0.5 * (outL + outR);
            outL = outR = m;
        }

        if (clipper)
        {
            outL = std::tanh (outL * 0.98) / 0.98;
            outR = std::tanh (outR * 0.98) / 0.98;
        }

        chL[n] = (float) outL;
        chR[n] = (float) outR;

        corrNum += outL * outR;
        corrDenL += outL * outL;
        corrDenR += outR * outR;
        rmsAcc += 0.5 * (outL * outL + outR * outR);

        if ((n & 3) == 0)
        {
            int wp = scopeWritePos.load (std::memory_order_relaxed);
            scopeL[wp].store ((float) outL, std::memory_order_relaxed);
            scopeR[wp].store ((float) outR, std::memory_order_relaxed);
            scopeWritePos.store ((wp + 1) % scopeSize, std::memory_order_relaxed);
        }

        writeIndex = (writeIndex + 1) % maxDelaySamples;
    }

    activeStepAtomic.store (currentStep, std::memory_order_relaxed);
    currentDelayLAtomic.store ((float) smoothedDelayL, std::memory_order_relaxed);
    currentDelayRAtomic.store ((float) smoothedDelayR, std::memory_order_relaxed);
    phaseGuardTriggeredAtomic.store (guardActive, std::memory_order_relaxed);

    double corr = corrNum / std::sqrt (corrDenL * corrDenR);
    correlationAtomic.store ((float) juce::jlimit (-1.0, 1.0, corr), std::memory_order_relaxed);
    rmsLevelAtomic.store ((float) std::sqrt (rmsAcc / (double) numSamples), std::memory_order_relaxed);
}

void OkrainaAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("presetIndex", currentPresetIndex, nullptr);
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void OkrainaAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName (apvts.state.getType()))
    {
        currentPresetIndex = xmlState->getIntAttribute ("presetIndex", 0);
        apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
    }
}

juce::AudioProcessorEditor* OkrainaAudioProcessor::createEditor()
{
    return new OkrainaAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new OkrainaAudioProcessor();
}
