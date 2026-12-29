// How pages change engine parameters. The host adapter implements it, so that knob movements are
// recorded as automation. Values are read directly from the engine's lock-free parameter state.
#pragma once

class ParameterGateway
{
public:
    virtual ~ParameterGateway() = default;
    virtual void beginChange (int parameterIndex) = 0;
    virtual void setNormalised (int parameterIndex, double value) = 0;
    virtual void endChange (int parameterIndex) = 0;
};
