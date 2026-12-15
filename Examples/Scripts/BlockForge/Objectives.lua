-- Occupancy objectives ignore cosmetics. Waste identity follows cells, not coordinates.
local Objectives={}
function Objectives.Inspect(board,order)
    local target={}
    for _,p in ipairs(order.Target) do target[p[2]*order.Width+p[1]]=true end
    local result={correct=0,missing=0,unwanted=0,waste=0,complete=false}
    for y=0,order.Height-1 do for x=0,order.Width-1 do
        local cell=board[y+1][x+1]
        if target[y*order.Width+x] then
            if cell then result.correct=result.correct+1 else result.missing=result.missing+1 end
        elseif cell then result.unwanted=result.unwanted+1 end
        if cell and cell.waste then result.waste=result.waste+1 end
    end end
    result.complete=result.missing==0 and result.unwanted==0 and result.waste==0
    return result
end
