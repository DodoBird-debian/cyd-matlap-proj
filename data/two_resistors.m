function [Rs,Rp] = two_resistors(R1,R2)
Rs=R1+R2;
Rp=R1*R2/(R1+R2);
end
