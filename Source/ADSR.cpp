/*
  ==============================================================================

	ADSR.cpp
	Created: Sep 2026
	Author:  prash

	Description: A simple ADSR (Attack, Decay, Sustain, Release) envelope generator implementation.
  ==============================================================================
*/

#include "ADSR.h"

namespace spandan
{

	void ADSR::prepare(double sampleRate) noexcept
	{
		currentSampleRate = (sampleRate > 1000.0) ? sampleRate : 44100.0;
		reset();
		calculateCoefficients();
	}

	void ADSR::reset() noexcept
	{
		currentState = State::Idle;
		outputLevel = 0.0f;
	}

	void ADSR::setParameters(const Parameters &newParams) noexcept
	{
		params.attackTimeSeconds = std::clamp(newParams.attackTimeSeconds, 0.001f, 30.0f);
		params.decayTimeSeconds = std::clamp(newParams.decayTimeSeconds, 0.001f, 30.0f);
		params.sustainLevel = std::clamp(newParams.sustainLevel, 0.0f, 1.0f);
		params.releaseTimeSeconds = std::clamp(newParams.releaseTimeSeconds, 0.001f, 30.0f);

		calculateCoefficients();
	}

	void ADSR::setAttackTime(float attackSeconds) noexcept
	{
		Parameters newParams = params;
		newParams.attackTimeSeconds = attackSeconds;
		setParameters(newParams);
	}

	void ADSR::setDecayTime(float decaySeconds) noexcept
	{
		Parameters newParams = params;
		newParams.decayTimeSeconds = decaySeconds;
		setParameters(newParams);
	}

	void ADSR::setSustainLevel(float sustain) noexcept
	{
		Parameters newParams = params;
		newParams.sustainLevel = sustain;
		setParameters(newParams);
	}

	void ADSR::setReleaseTime(float releaseSeconds) noexcept
	{
		Parameters newParams = params;
		newParams.releaseTimeSeconds = releaseSeconds;
		setParameters(newParams);
	}

	void ADSR::calculateCoefficients() noexcept
	{
		const auto calcRate = [this](float timeSec, float ratio) -> std::pair<float, float>
		{
			const float samples = std::max(1.0f, timeSec * static_cast<float>(currentSampleRate));
			const float coef = std::exp(-std::log((1.0f + ratio) / ratio) / samples);
			const float base = (ratio <= 0.001f) ? -ratio * (1.0f - coef) : (1.0f + ratio) * (1.0f - coef);
			return {coef, base};
		};

		// Attack: targets (1.0 + targetRatioA)
		const float attackSamples = std::max(1.0f, params.attackTimeSeconds * static_cast<float>(currentSampleRate));
		attackCoef = std::exp(-std::log((1.0f + targetRatioA) / targetRatioA) / attackSamples);
		attackBase = (1.0f + targetRatioA) * (1.0f - attackCoef);

		// Decay: targets (params.sustainLevel - targetRatioDR)
		const float decaySamples = std::max(1.0f, params.decayTimeSeconds * static_cast<float>(currentSampleRate));
		decayCoef = std::exp(-std::log((1.0f + targetRatioDR) / targetRatioDR) / decaySamples);
		decayBase = (params.sustainLevel - targetRatioDR) * (1.0f - decayCoef);

		// Release: targets (-targetRatioDR)
		const float releaseSamples = std::max(1.0f, params.releaseTimeSeconds * static_cast<float>(currentSampleRate));
		releaseCoef = std::exp(-std::log((1.0f + targetRatioDR) / targetRatioDR) / releaseSamples);
		releaseBase = -targetRatioDR * (1.0f - releaseCoef);
	}

	void ADSR::noteOn() noexcept
	{
		// Smooth retrigger: start attack from current level without resetting to 0
		currentState = State::Attack;
	}

	void ADSR::noteOff() noexcept
	{
		if (currentState != State::Idle)
		{
			currentState = State::Release;
		}
	}

	float ADSR::processSample(const float input, const float *modulationOffsets) noexcept
	{
		juce::ignoreUnused(input);

		if (currentState == State::Idle)
		{
			outputLevel = 0.0f;
			return 0.0f;
		}

		// Apply sustain level modulation if provided
		float effectiveSustain = params.sustainLevel;

		if (modulationOffsets != nullptr)
		{
			effectiveSustain += modulationOffsets[static_cast<size_t>(ParameterID::Sustain)];
			effectiveSustain = std::clamp(effectiveSustain, 0.0f, 1.0f);
		}

		switch (currentState)
		{
		case State::Attack:
		{
			outputLevel = attackBase + outputLevel * attackCoef;
			if (outputLevel >= 1.0f)
			{
				outputLevel = 1.0f;
				currentState = State::Decay;
			}
			break;
		}
		case State::Decay:
		{
			outputLevel = decayBase + outputLevel * decayCoef;
			if (outputLevel <= effectiveSustain)
			{
				outputLevel = effectiveSustain;
				currentState = State::Sustain;
			}
			break;
		}
		case State::Sustain:
		{
			outputLevel = effectiveSustain;
			break;
		}
		case State::Release:
		{
			outputLevel = releaseBase + outputLevel * releaseCoef;
			if (outputLevel <= 0.0001f)
			{
				outputLevel = 0.0f;
				currentState = State::Idle;
			}
			break;
		}
		case State::Idle:
		default:
			outputLevel = 0.0f;
			break;
		}

		// Unipolar bounded output [0.0, 1.0]
		outputLevel = std::clamp(outputLevel, 0.0f, 1.0f);
		return outputLevel;
	}
}
