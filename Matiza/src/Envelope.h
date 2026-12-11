#pragma once

// Envelope ADSR da voz (RF27). C++ puro, sem JUCE: testável sozinho.
//
// Faz exatamente as mesmas contas do juce::ADSR que a voz usava até a v0.18 (segmentos
// lineares; mesmas conversões float/double), então sets antigos soam iguais. A diferença:
// os tempos podem mudar a qualquer momento, inclusive durante o release, porque agora a matriz
// modula Attack, Decay e Release (RF27).
//
// No juce::ADSR, mudar os parâmetros durante o release recalculava a velocidade do release a
// partir do SUSTAIN, e não do nível em que a nota estava ao ser solta: a curva deformava, e com
// sustain 0 a nota era cortada de uma vez. Aqui a velocidade do release usa sempre o nível do
// início do release.
class Envelope
{
public:
    struct Parameters
    {
        float attack = 0.1f, decay = 0.1f, sustain = 1.0f, release = 0.1f; // segundos; sustain 0..1

        bool operator== (const Parameters&) const = default;
    };

    enum class Stage { idle, attack, decay, sustain, release };

    void setSampleRate (double newSampleRate) noexcept { sampleRate = newSampleRate; recalculateRates(); }

    // Pode ser chamado a qualquer momento (a cada 32 amostras, com a matriz).
    void setParameters (const Parameters& newParameters) noexcept
    {
        parameters = newParameters;
        recalculateRates();
    }

    const Parameters& getParameters() const noexcept { return parameters; }
    bool  isActive() const noexcept { return stage != Stage::idle; }
    Stage getStage() const noexcept { return stage; }
    float getValue() const noexcept { return value; }

    void reset() noexcept
    {
        value = 0.0f;
        stage = Stage::idle;
    }

    // Começa do nível atual (redisparar uma nota soando não estala).
    void noteOn() noexcept
    {
        if (attackRate > 0.0f)
        {
            stage = Stage::attack;
        }
        else if (decayRate > 0.0f)
        {
            value = 1.0f;
            stage = Stage::decay;
        }
        else
        {
            value = parameters.sustain;
            stage = Stage::sustain;
        }
    }

    void noteOff() noexcept
    {
        if (stage == Stage::idle)
            return;

        if (parameters.release > 0.0f)
        {
            releaseStartLevel = value;
            releaseRate = static_cast<float> (value / (parameters.release * sampleRate));
            stage = Stage::release;
        }
        else
        {
            reset();
        }
    }

    float getNextSample() noexcept
    {
        switch (stage)
        {
            case Stage::idle:
                return 0.0f;

            case Stage::attack:
                value += attackRate;
                if (value >= 1.0f)
                {
                    value = 1.0f;
                    goToNextStage();
                }
                break;

            case Stage::decay:
                value -= decayRate;
                if (value <= parameters.sustain)
                {
                    value = parameters.sustain;
                    goToNextStage();
                }
                break;

            case Stage::sustain:
                value = parameters.sustain;
                break;

            case Stage::release:
                value -= releaseRate;
                if (value <= 0.0f)
                    goToNextStage();
                break;
        }
        return value;
    }

private:
    static float rate (float distance, float timeInSeconds, double sr) noexcept
    {
        return timeInSeconds > 0.0f ? static_cast<float> (distance / (timeInSeconds * sr)) : -1.0f;
    }

    void recalculateRates() noexcept
    {
        attackRate = rate (1.0f, parameters.attack, sampleRate);
        decayRate  = rate (1.0f - parameters.sustain, parameters.decay, sampleRate);

        // A diferença para o juce::ADSR: no release, a distância é o nível do início do release.
        releaseRate = rate (stage == Stage::release ? releaseStartLevel : parameters.sustain,
                            parameters.release, sampleRate);

        if ((stage == Stage::attack && attackRate <= 0.0f)
            || (stage == Stage::decay && (decayRate <= 0.0f || value <= parameters.sustain))
            || (stage == Stage::release && releaseRate <= 0.0f))
            goToNextStage();
    }

    void goToNextStage() noexcept
    {
        switch (stage)
        {
            case Stage::attack:  stage = decayRate > 0.0f ? Stage::decay : Stage::sustain; break;
            case Stage::decay:   stage = Stage::sustain; break;
            case Stage::release: reset(); break;
            case Stage::idle:
            case Stage::sustain: break;
        }
    }

    Parameters parameters;
    double sampleRate = 44100.0;
    Stage stage = Stage::idle;
    float value = 0.0f;
    float attackRate = 0.0f, decayRate = 0.0f, releaseRate = 0.0f;
    float releaseStartLevel = 0.0f;
};
