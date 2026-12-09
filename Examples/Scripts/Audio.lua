local ticks = 0
return {
    OnCreate = function(self)
        self:PlayAudio()
    end,
    OnUpdate = function(self, dt)
        ticks = ticks + 1
        if ticks == 2 then self:PauseAudio() end
        if ticks == 3 then self:ResumeAudio() end
        if ticks == 7 then self:StopAudio() end
    end,
    OnDestroy = function(self)
        if self:IsAlive() then self:StopAudio() end
    end
}
