-- Exercises the public gameplay API with real project assets and services.
-- QA launches this scene with --silent-audio; all assertions are intentional.
local ticks = 0
local runtimeCamera, cameraFov, cameraNear, cameraFar
local function number(value) assert(type(value) == 'number') end
local function boolean(value) assert(type(value) == 'boolean') end

return {
    OnCreate = function(self)
        assert(self:IsAlive() and Aster.FindEntity(self:GetUUID()) == self)
        assert(#Aster.GetEntities() == 5)
        runtimeCamera = Aster.FindEntity('0b4d5bb5-54e8-4e7d-9e00-000000000300')
        cameraFov,cameraNear,cameraFar = runtimeCamera:GetCamera()
        local temp = Aster.CreateEntity('Validation temporary')
        temp:SetName('Temporary renamed'); assert(temp:GetName() == 'Temporary renamed')
        local x,y,z = temp:GetPosition(); assert(x == 0 and y == 0 and z == 0)
        x,y,z = temp:GetScale(); assert(x == 1 and y == 1 and z == 1)
        local w; w,x,y,z = temp:GetRotation(); assert(w == 1 and x == 0 and y == 0 and z == 0)
        temp:SetPosition(20,2,0); temp:SetScale(1,1,1); temp:SetRotation(1,0,0,0)

        assert(temp:GetCamera() == nil)
        temp:SetCamera(1,0.25,100)
        local f,n,c = temp:GetCamera(); assert(f == 1 and n == 0.25 and c == 100)
        assert(temp:RemoveCamera())
        local asset,mesh = self:GetMeshRenderer()
        assert(self:RemoveMeshRenderer()); self:SetMeshRenderer(asset,mesh)

        local lighting = Aster.FindEntity('0b4d5bb5-54e8-4e7d-9e00-000000000301')
        local hdr,intensity,rotation = lighting:GetEnvironment()
        assert(lighting:RemoveEnvironment()); lighting:SetEnvironment(hdr,intensity,rotation)
        local ev,shadows,ao,radius,bias,strength = lighting:GetRenderSettings()
        assert(lighting:RemoveRenderSettings())
        lighting:SetRenderSettings(ev,shadows,ao,radius,bias,strength)
        local r,g,b,i = self:GetDirectionalLight()
        assert(self:RemoveDirectionalLight()); self:SetDirectionalLight(r,g,b,i)

        assert(temp:GetScript() == nil and not temp:RemoveScript())
        temp:SetScript('Scripts/Bounce.lua'); assert(temp:GetScript() == 'Scripts/Bounce.lua')
        assert(temp:RemoveScript())
        self:SetScript(self:GetScript())
        local sound,volume,loop,spatial,autoplay = self:GetAudioSource()
        assert(self:RemoveAudioSource())
        self:SetAudioSource(sound,volume,loop,spatial,autoplay)
        self:PlayAudio(); assert(self:IsAudioPlaying())
        self:PauseAudio(); assert(not self:IsAudioPlaying())
        self:ResumeAudio(); assert(self:IsAudioPlaying())
        self:StopAudio(); assert(not self:IsAudioPlaying())
        self:PlayAudio()

        temp:SetBoxBody(0.5,0.5,0.5)
        temp:SetRigidBody('dynamic',2,0.5,0.25,0,false,true,0,0,0)
        local motion,mass,friction,restitution,gravity,sensor,continuous,vx,vy,vz = temp:GetRigidBody()
        assert(motion == 'dynamic' and mass == 2 and gravity == 0 and not sensor and continuous)
        temp:SetLinearVelocity(0,0,0); temp:AddImpulse(1,0,0)
        vx,vy,vz = temp:GetLinearVelocity(); assert(vx > 0 and vy == 0 and vz == 0)
        temp:SetLinearVelocity(0,0,0)
        temp:SetAngularVelocity(0,0,1); temp:AddAngularImpulse(0,0,0.1)
        local ax,ay,az = temp:GetAngularVelocity(); assert(ax == 0 and ay == 0 and az > 1)
        temp:SetAngularVelocity(0,0,0)
        temp:SetSphereBody(0.5); temp:SetCapsuleBody(0.5,0.5)
        local shape,rad,height = temp:GetCollider(); assert(shape == 'capsule' and rad == 0.5 and height == 0.5)
        local hit,fraction,px,py,pz,nx,ny,nz = Aster.RayCast(20,5,0,0,-6,0)
        assert(hit == temp and fraction > 0 and fraction < 1 and ny > 0)
        local nearby = Aster.OverlapSphere(20,2,0,0.25)
        assert(#nearby == 1 and nearby[1] == temp)
        assert(#Aster.OverlapSphere(40,2,0,0.25) == 0)
        assert(#temp:OverlapBody() == 0)
        temp:SetRigidBody('kinematic',2,0.5,0.25,0,false,true,0,0,0)
        temp:MoveKinematic(20,2.5,0,1,0,0,0)
        assert(temp:RemovePhysicsBody() and temp:GetRigidBody() == nil and temp:GetCollider() == nil)
        temp:Destroy(); assert(not temp:IsAlive())

        local spawned = Aster.SpawnPrefab('Prefabs/Sphere.aster.json',0,8,0)
        assert(#spawned == 1 and spawned[1]:GetUUID() ~= self:GetUUID())
        spawned[1]:Destroy()
        self:SetSphereBody(1)
        self:SetRigidBody('dynamic',1,0.5,0.6,1,false,true,0,0,0)
        self:SetName('Validation ready')
    end,
    OnUpdate = function(self, dt)
        assert(dt > 0.016 and dt < 0.017)
        boolean(Aster.Input.IsKeyDown('Space'))
        boolean(Aster.Input.WasKeyPressed('Space'))
        boolean(Aster.Input.WasKeyReleased('Space'))
        boolean(Aster.Input.IsMouseDown('Left'))
        boolean(Aster.Input.WasMousePressed('Left'))
        boolean(Aster.Input.WasMouseReleased('Left'))
        boolean(Aster.Input.IsFocused())
        local x,y = Aster.Input.GetCursorPosition(); number(x); number(y)
        local w,h=Aster.Input.GetViewportSize(); if w then number(w); number(h) end
        local clickX=Aster.Input.GetMousePressRay('Left'); if clickX then number(clickX) end
        local ox,oy,oz,dx,dy,dz=Aster.Input.GetCursorRay(); if ox then number(ox); number(oy); number(oz); number(dx); number(dy); number(dz) end
        x,y = Aster.Input.GetScroll(); number(x); number(y)
        ticks = ticks + 1
        -- Removing the selected camera must not leave the runtime caching its component.
        if ticks == 1 then assert(runtimeCamera:RemoveCamera()) end
        if ticks == 2 then runtimeCamera:SetCamera(cameraFov,cameraNear,cameraFar) end
        self:SetName('Validation tick ' .. ticks)
    end,
    OnDestroy = function(self)
        self:StopAudio()
        self:SetName('Validation stopped')
    end
}
