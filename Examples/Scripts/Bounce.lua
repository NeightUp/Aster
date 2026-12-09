-- Each sphere receives an independent copy of these locals.
local ticks = 0
return {
    OnCreate = function(self)
        assert(self:IsAlive())
    end,
    OnUpdate = function(self, dt)
        ticks = ticks + 1
        local x, y, z = self:GetPosition()
        local vx, vy, vz = self:GetLinearVelocity()
        if y < 1.05 and math.abs(vy) < 0.25 then
            self:SetLinearVelocity(vx, 5, vz)
        end
    end,
    OnDestroy = function(self)
        -- Self may already be dead when a removed entity is cleaned up.
    end
}
