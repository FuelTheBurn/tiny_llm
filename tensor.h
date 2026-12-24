#pragma once

#include <queue>
#include <mutex>
#include <condition_variable>
#include <functional>
#include <thread>
#include <iostream>
#include <string>
#include <thread>
#include <future>
#include <cassert>
#include <stdexcept>


class Tensor
{
public:
    Tensor(const size_t row, const size_t col) : _row(row), _col(col) {
        _v.resize(row * col, 0);
    }
    //if at is called by a const Tensor it returns a copy of the value, if at is called by a non const Tensor it returns a reference to the value
    float at(size_t i, size_t j) const {
        return _v[i*_col + j];
    }
    float& at(size_t i, size_t j) {
        return _v[i*_col + j];
    }
    Tensor matmul(const Tensor& other) const { //T& binds to non-const lvalues, const T& binds to anything
        
        assert(_col == other._row);
        Tensor ans(_row, other._col);  

        //1.7 s for 512x512 matmul 512x1024, checksum -778.753
        // for(size_t i = 0; i < ans._row; i++) {
        //     for(size_t j = 0; j < ans._col; j++) {
        //         for(size_t k = 0; k < _col; k++) {
        //             //matmul is const so this->at will call the const version of at
        //             ans.at(i, j) += this->at(i, k) * other.at(k, j); //other is const so it calls the const version of at
        //         }
        //     }
        // }
        
        //0.23 s for 512x512 matmul 512x1024, checksum -778.753
        // for(size_t j = 0; j < ans._col; j++) { 
        //     std::vector<float> temp_col;
        //     for(size_t k = 0; k < _col; k++) {
        //         temp_col.push_back(other.at(k, j));
        //     }    
        //     for(size_t i = 0; i < ans._row; i++) {
        //         for(size_t k = 0; k < _col; k++) {
        //             ans.at(i, j) += this->at(i, k) * temp_col[k];
        //         }    
        //     }
        // }

        //0.23 s for 512x512 matmul 512x1024, checksum -778.753
        for(size_t i = 0; i < ans._row; i++) {
            for(size_t k = 0; k < _col; k++) {
                for(size_t j = 0; j < ans._col; j++) {
                    ans.at(i, j) += this->at(i,k) * other.at(k,j);
                }
            }

        }
        return ans;
    }



    size_t rows() const { return _row;}
    size_t cols() const { return _col;}

private:
    size_t _row;
    size_t _col;
    std::vector<float> _v;
};