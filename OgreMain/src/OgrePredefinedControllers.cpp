/*
-----------------------------------------------------------------------------
This source file is part of OGRE
    (Object-oriented Graphics Rendering Engine)
For the latest info, see http://www.ogre3d.org/

Copyright (c) 2000-2014 Torus Knot Software Ltd

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
-----------------------------------------------------------------------------
*/
#include "OgreStableHeaders.h"
#include "OgrePredefinedControllers.h"
#include "OgreTextureUnitState.h"

namespace Ogre
{
    //-----------------------------------------------------------------------
    // FrameTimeControllerValue
    //-----------------------------------------------------------------------
    FrameTimeControllerValue::FrameTimeControllerValue()
    {
        // Register self
        Root::getSingleton().addFrameListener(this);
        mFrameTime = 0;
        mTimeFactor = 1;
        mFrameDelay = 0;
        mElapsedTime = 0;

    }
    //-----------------------------------------------------------------------
    bool FrameTimeControllerValue::frameStarted(const FrameEvent &evt)
    {
        if(mFrameDelay) 
        {
            // Fixed frame time
            mFrameTime = mFrameDelay;
            mTimeFactor =  mFrameDelay / evt.timeSinceLastFrame;
        }
        else 
        {
            // Save the time value after applying time factor
            mFrameTime = mTimeFactor * evt.timeSinceLastFrame;
        }
        // Accumulate the elapsed time
        mElapsedTime += mFrameTime;
        return true;
    }
    //-----------------------------------------------------------------------
    void FrameTimeControllerValue::setTimeFactor(Real tf) {
        if(tf >= 0) 
        {
            mTimeFactor = tf;
            mFrameDelay = 0;
        }
    }
    //-----------------------------------------------------------------------
    void FrameTimeControllerValue::setFrameDelay(Real fd) {
        mTimeFactor = 0;
        mFrameDelay = fd;
    }
    //-----------------------------------------------------------------------
    // TextureFrameControllerValue
    //-----------------------------------------------------------------------
    TextureFrameControllerValue::TextureFrameControllerValue(TextureUnitState* t)
    {
        mTextureLayer = t;
    }
    //-----------------------------------------------------------------------
    float TextureFrameControllerValue::getValue(void) const
    {
        int numFrames = mTextureLayer->getNumFrames();
        return ((float)mTextureLayer->getCurrentFrame() / (float)numFrames);
    }
    //-----------------------------------------------------------------------
    void TextureFrameControllerValue::setValue(float value)
    {
        int numFrames = mTextureLayer->getNumFrames();
        mTextureLayer->setCurrentFrame(numFrames ? (int)(value * numFrames) % numFrames : 0);
    }
    //-----------------------------------------------------------------------
    // TexCoordModifierControllerValue
    //-----------------------------------------------------------------------
    TexCoordModifierControllerValue::TexCoordModifierControllerValue(TextureUnitState* t,
        bool translateU, bool translateV, bool scaleU, bool scaleV, bool rotate )
    {
        mTextureLayer = t;
        mTransU = translateU;
        mTransV = translateV;
        mScaleU = scaleU;
        mScaleV = scaleV;
        mRotate = rotate;
    }
    //-----------------------------------------------------------------------
    float TexCoordModifierControllerValue::getValue() const
    {
        if (mTransU)
        {
            return mTextureLayer->getTextureUScroll();
        }
        else if (mTransV)
        {
            return mTextureLayer->getTextureVScroll();
        }
        else if (mScaleU)
        {
            return mTextureLayer->getTextureUScale();
        }
        else if (mScaleV)
        {
            return mTextureLayer->getTextureVScale();
        }
        else if (mRotate)
        {
            return mTextureLayer->getTextureRotate().valueRadians() / Math::TWO_PI;
        }
        // Shouldn't get here
        return 0;
    }
    //-----------------------------------------------------------------------
    void TexCoordModifierControllerValue::setValue(float value)
    {
        if (mTransU)
        {
            mTextureLayer->setTextureUScroll(value);
        }
        if (mTransV)
        {
            mTextureLayer->setTextureVScroll(value);
        }
        if (mScaleU)
        {
            mTextureLayer->setTextureUScale(value);
        }
        if (mScaleV)
        {
            mTextureLayer->setTextureVScale(value);
        }
        if (mRotate)
        {
            mTextureLayer->setTextureRotate(Radian(value * Math::TWO_PI));
        }
    }
    //-----------------------------------------------------------------------
    //-----------------------------------------------------------------------
    FloatGpuParameterControllerValue::FloatGpuParameterControllerValue(
            const GpuProgramParametersSharedPtr& params, size_t index) :
        mParams(params), mParamIndex(index)
    {
    }
    //-----------------------------------------------------------------------
    float FloatGpuParameterControllerValue::getValue(void) const
    {
        // do nothing, reading from a set of params not supported
        return 0.0f;
    }
    //-----------------------------------------------------------------------
    void FloatGpuParameterControllerValue::setValue(float val)
    {
        Vector4 v4 = Vector4(0,0,0,0);
        v4.x = val;
        mParams->setConstant(mParamIndex, v4);
    }
    //-----------------------------------------------------------------------
    // PassthroughControllerFunction
    //-----------------------------------------------------------------------
    PassthroughControllerFunction::PassthroughControllerFunction(bool delta) 
        : ControllerFunction<float>(delta)
    {
    }
    //-----------------------------------------------------------------------
    float PassthroughControllerFunction::calculate(float source)
    {
        return getAdjustedInput(source);

    }
    //-----------------------------------------------------------------------
    // AnimationControllerFunction
    //-----------------------------------------------------------------------
    AnimationControllerFunction::AnimationControllerFunction(Real sequenceTime, Real timeOffset) 
        : ControllerFunction<float>(false)
    {
        mSeqTime = sequenceTime;
        mTime = timeOffset;
    }
    //-----------------------------------------------------------------------
    float AnimationControllerFunction::calculate(float source)
    {
        // Assume source is time since last update
        mTime += source;
        // Wrap
        while (mTime >= mSeqTime) mTime -= mSeqTime;
        while (mTime < 0) mTime += mSeqTime;

        // Return parametric
        return mTime / mSeqTime;
    }
    //-----------------------------------------------------------------------
    void AnimationControllerFunction::setTime(Real timeVal)
    {
        mTime = timeVal;
    }
    //-----------------------------------------------------------------------
    void AnimationControllerFunction::setSequenceTime(Real seqVal)
    {
        mSeqTime = seqVal;
    }
    //-----------------------------------------------------------------------
    // ScaleControllerFunction
    //-----------------------------------------------------------------------
    ScaleControllerFunction::ScaleControllerFunction(Real factor, bool delta) : ControllerFunction<float>(delta)
    {
        mScale = factor;
    }
    //-----------------------------------------------------------------------
    float ScaleControllerFunction::calculate(float source)
    {
        return getAdjustedInput(source * mScale);

    }
    //-----------------------------------------------------------------------
    // WaveformControllerFunction
    //-----------------------------------------------------------------------
    WaveformControllerFunction::WaveformControllerFunction(WaveformType wType, Real base,  Real frequency, Real phase, Real amplitude, bool delta, Real dutyCycle)
        :ControllerFunction<float>(delta)
    {
        mWaveType = wType;
        mBase = base;
        mFrequency = frequency;
        mPhase = phase;
        mAmplitude = amplitude;
        mDeltaCount = phase;
        mDutyCycle = dutyCycle;
    }
    //-----------------------------------------------------------------------
    Real WaveformControllerFunction::getAdjustedInput(Real input)
    {
        Real adjusted = ControllerFunction<float>::getAdjustedInput(input);

        // If not delta, adjust by phase here
        // (delta inputs have it adjusted at initialisation)
        if (!mDeltaInput)
        {
            adjusted += mPhase;
        }

        return adjusted;
    }
    //-----------------------------------------------------------------------
    float WaveformControllerFunction::calculate(float source)
    {
        Real input = getAdjustedInput(source * mFrequency);
        Real output = 0;
        // For simplicity, factor input down to {0,1)
        input = std::fmod(input, Real(1));
        if(input < 0) input += 1;

        // Calculate output in -1..1 range
        switch (mWaveType)
        {
        case WFT_SINE:
            output = Math::Sin(Radian(input * Math::TWO_PI));
            break;
        case WFT_TRIANGLE:
            if (input < 0.25)
                output = input * 4;
            else if (input >= 0.25 && input < 0.75)
                output = 1.0f - ((input - 0.25f) * 4.0f);
            else
                output = ((input - 0.75f) * 4.0f) - 1.0f;

            break;
        case WFT_SQUARE:
            if (input <= 0.5f)
                output = 1.0f;
            else
                output = -1.0f;
            break;
        case WFT_SAWTOOTH:
            output = (input * 2.0f) - 1.0f;
            break;
        case WFT_INVERSE_SAWTOOTH:
            output = -((input * 2.0f) - 1.0f);
            break;
        case WFT_PWM:
            if( input <= mDutyCycle )
                output = 1.0f;
            else
                output = -1.0f;
            break;
        }

        // Scale output into 0..1 range and then by base + amplitude
        return mBase + ((output + 1.0f) * 0.5f * mAmplitude);


    }
    //-----------------------------------------------------------------------
    // LinearControllerFunction
    //-----------------------------------------------------------------------
    LinearControllerFunction::LinearControllerFunction(const std::vector<Real>& keys, const std::vector<Real>& values, Real frequency, bool deltaInput) :
            ControllerFunction<float>(deltaInput), mFrequency(frequency), mKeys(keys), mValues(values) {
        assert(mKeys.size() == mValues.size());
    }
    //-----------------------------------------------------------------------
    float LinearControllerFunction::calculate(float source) {
        Real input = getAdjustedInput(source*mFrequency);

        auto it = std::upper_bound(mKeys.begin(), mKeys.end(), input);
        size_t idx = Math::Clamp<size_t>(it - mKeys.begin(), 1, mKeys.size() - 1) - 1;

        Real alpha = Math::inverseLerp(mKeys[idx], mKeys[idx + 1], input);
        return Math::lerp(mValues[idx], mValues[idx + 1], alpha);
    }
}

