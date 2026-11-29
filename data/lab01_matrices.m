% Experiment 1 - creating and indexing matrices
clear; clc;
E=[12 15 18 14 16;20 22 25 21 24;8 9 10 11 12;30 28 32 31 29];
disp('Energy table (kWh)'); disp(E);
disp('Labs 1 and 4, all days'); disp(E([1 end],:));
X=E; X(2,3)=26;
assert(E(2,3)==25); assert(X(2,3)==26);
f=50:50:500; disp(f);
disp('Lab 01 OK');
