% Experiment 6 - for / while / continue / break
clear;
V=9; Rs=100:100:500; P=zeros(1,length(Rs));
for k=1:length(Rs)
 P(k)=V^2/Rs(k);
end
disp('Resistor powers'); disp(P);
S=0; k=0;
while S<=100
 k=k+1; S=S+k;
end
fprintf('First sum above 100: N=%d S=%d\n',k,S);
assert(k==14); assert(S==105);
for k=1:20
 if k==2
  continue;
 end
 if k^2>200
  break;
 end
end
assert(k==15);
[seriesR,parallelR]=two_resistors(100,200);
assert(seriesR==300); assert(abs(parallelR-66.6667)<0.001);
disp('Lab 06 OK');
